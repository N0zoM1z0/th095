#include "SceneSelect.hpp"
#include "AnmDrawLayer.hpp"
#include "AnmTextureFormat.hpp"
#include "SceneSelectAnm.hpp"
#include "FrontEndController.hpp"
#include "TitleVersionAnm.hpp"
#include "TitleSharedAnm.hpp"
#include "TextAnmScript.hpp"
#include "AnmManager.hpp"
#include "ControllerInputSlot.hpp"
#include "SupervisorLockSlot.hpp"

#include "ResultScreen.hpp"
#include "SoundPlayer.hpp"

#include <stdlib.h>

namespace th095
{

enum
{
    // The list shows the first three groups, then six, and afterwards grows
    // with the highest unlocked group.
    SCENE_SELECT_FIRST_PAGE_GROUPS = 3,
    SCENE_SELECT_SECOND_PAGE_GROUPS = 6,
    SCENE_SELECT_OPEN_FRAMES = 30,
    // Changing group rewinds the state timer to here, which blocks input for
    // the remaining frames of the slide.
    SCENE_SELECT_GROUP_SWITCH_FRAME = 20,
    SCENE_GROUP_TINT_FRAMES = 60,
    SCENE_PREVIEW_QUEUE_CAPACITY = 5,
    SCENE_LOAD_QUEUE_CAPACITY = 16,
    SCENE_COMMENT_TEXT_COLOR = 0x00efcfcf,
};

#define SCENE_BEST_SHOT_TEXTURE_SIZE 256.0f

// The last group and a transition into any locked group share the word
// at 0x004A588C. Initial entry into a locked group uses a separate tint.
u32 g_SceneGroupColors[SCENE_GROUP_COUNT] = {
    0xffffc0c0, 0xffc0d0ff, 0xffbfffff, 0xffffffc0,
    0xffffc0c0, 0xffc0ffd0, 0xffffb0b0, 0xffe0c0ff,
    0xffffc0e0, 0xffffb0ff, 0xff808080, 0xff8080ff};
u32 g_SceneLockedInitialColor = 0xffffffff;

// Keep the lookup expression at each call site: wrapping it in an inline
// function changes VC7.1 temporary allocation. The POD call returns the
// canonical VM, so the rest of this update uses AnmVm directly.
#define SCENE_MENU_VM(handle) (g_AnmManager->GetVm(handle))

static __forceinline void FreeSceneOwned(void *Block)
{
    free(Block);
}

static __forceinline u16 SceneInputAnd(u16 input, u16 mask)
{
    return input & mask;
}

static __forceinline u16 ScenePreviousInputMask()
{
    return TH_BUTTON_UP;
}

static __forceinline u16 SceneNextInputMask()
{
    return TH_BUTTON_DOWN;
}

#define SET_SCENE_VM_VISIBILITY(view, vmIndex, condition)      \
    if (!(condition))                                          \
    {                                                          \
        SCENE_MENU_VM(view->vmIds[vmIndex])->drawEnabled = 0;  \
    }                                                          \
    else                                                       \
    {                                                          \
        SCENE_MENU_VM(view->vmIds[vmIndex])->drawEnabled = 1;  \
    }

static __forceinline void SceneSelectClearPreviewVm(FrontEndController *view)
{
    AnmVmIdStorage clearedVmId = {0};
    view->vmIds.values[SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT] = clearedVmId;
}

static __forceinline void SceneSelectCreateVm(
    FrontEndController *view, i32 vmIndex)
{
    view->vmIds[vmIndex] = view->sceneAnm->CreateVm(vmIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

static __forceinline void SceneSelectCreateInitialSceneVm(FrontEndController *view, i32 initialSceneIndex)
{
    SceneSelectCreateVm(
        view, initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST);
    SceneSelectCreateVm(
        view, initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST);
    SceneSelectCreateVm(
        view, initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST);

    SET_SCENE_VM_VISIBILITY(
        view, initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST,
        g_ResultSaveData
                ->scoreEntries[
                    g_SceneGroups[view->groupCursor.GetCurrent()]
                                 [initialSceneIndex]
                                     .scoreEntryIndex]
                .score != 0);
    if (g_ResultSaveData->IsSceneGroupUnlocked(
            view->groupCursor.GetCurrent()) == 0)
    {
        SCENE_MENU_VM(view->vmIds[initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST])->drawEnabled = 0;
        SCENE_MENU_VM(view->vmIds[initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST])->drawEnabled = 0;
        SCENE_MENU_VM(view->vmIds[initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST])->drawEnabled = 0;
    }
}

static __forceinline void SceneSelectCreateNewGroupSceneVm(FrontEndController *view, i32 newGroupIndex, i32 groupDirection)
{
    SceneSelectCreateVm(
        view, newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST);
    SceneSelectCreateVm(
        view, newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST);
    SceneSelectCreateVm(
        view, newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST);
    view->vmIds.SetInterrupt(
        newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST,
        groupDirection > 0 ? SCENE_ROW_SLIDE_IN_FROM_RIGHT : SCENE_ROW_SLIDE_IN_FROM_LEFT);
    view->vmIds.SetInterrupt(
        newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST,
        groupDirection > 0 ? SCENE_ROW_SLIDE_IN_FROM_RIGHT : SCENE_ROW_SLIDE_IN_FROM_LEFT);
    view->vmIds.SetInterrupt(
        newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST,
        groupDirection > 0 ? SCENE_ROW_SLIDE_IN_FROM_RIGHT : SCENE_ROW_SLIDE_IN_FROM_LEFT);

    SET_SCENE_VM_VISIBILITY(
        view, newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST,
        g_ResultSaveData
                ->scoreEntries[
                    g_SceneGroups[view->groupCursor.GetCurrent()]
                                 [newGroupIndex]
                                     .scoreEntryIndex]
                .score != 0);
    if (g_ResultSaveData->IsSceneGroupUnlocked(
            view->groupCursor.GetCurrent()) == 0)
    {
        SCENE_MENU_VM(view->vmIds[newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST])->drawEnabled = 0;
        SCENE_MENU_VM(view->vmIds[newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST])->drawEnabled = 0;
        SCENE_MENU_VM(view->vmIds[newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST])->drawEnabled = 0;
    }
}

static __forceinline SceneScoreRecordFlagBits *SceneSelectScoreFlagsAt(
    ResultSaveData *saveData, i32 scoreIndex)
{
    return &saveData->scoreEntries[scoreIndex].flagBits;
}

ChainCallbackResult FrontEndController::UpdateSceneSelect()
{
    // The scene cursor remembers one selection per group.
#define ACTIVE_SCENE_CURSOR (this->sceneCursors[this->groupCursor.GetCurrent()])
    i32 i;
    i32 groupDirection;

    /* Consume pending texture uploads before the asynchronous queues. */
    if (this->pendingTextures.count != 0)
    {
        if (this->pendingTextures.count == 1)
        {
            g_AnmManager->LoadTexture(
                &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_PORTRAIT],
                this->pendingTextures.primaryData[0],
                this->pendingTextures.primarySize[0],
                ANM_TEXTURE_FORMAT_A8R8G8B8, 0, ANM_TEXTURE_UPLOAD_EMBEDDED);
            this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_PORTRAIT].texture->PreLoad();
            g_AnmManager->LoadTexture(
                &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_PORTRAIT_LOWER],
                this->pendingTextures.secondaryData[0],
                this->pendingTextures.secondarySize[0],
                ANM_TEXTURE_FORMAT_A8R8G8B8, 0, ANM_TEXTURE_UPLOAD_EMBEDDED);
            this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_PORTRAIT_LOWER].texture->PreLoad();
        }
        FreeSceneOwned(this->pendingTextures.primaryData[0]);
        this->pendingTextures.primaryData[0] = 0;
        FreeSceneOwned(this->pendingTextures.secondaryData[0]);
        this->pendingTextures.secondaryData[0] = 0;

        g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
#include "FrontEndPendingTextureAdvance.inl"
        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;

        if (this->pendingTextures.count == 0)
        {
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT, SCENE_SELECT_ANM_REVEAL_ASSET);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER, SCENE_SELECT_ANM_REVEAL_ASSET);
        }
    }
    else
    {
        if (this->loadedGroupQueue.Size() != 0)
        {
            // A negative entry reports a group preview without a scene part.
            if (this->loadedGroupQueue.Front() >= 0)
            {
                if (this->loadedGroupQueue.Size() == 1)
                {
                    g_AnmManager->LoadTexture(
                        &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD],
                        this->groupPreviewDataQueue.Front(), this->groupPreviewSizeQueue.Front(),
                        ANM_TEXTURE_FORMAT_A4R4G4B4, 0, ANM_TEXTURE_UPLOAD_EMBEDDED);
                    g_AnmManager->LoadTextureRegion(
                        &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD],
                        this->scenePreviewDataQueue.Front(), this->scenePreviewSizeQueue.Front(),
                        ANM_TEXTURE_FORMAT_A4R4G4B4, 0, ANM_TEXTURE_UPLOAD_EMBEDDED,
                        SCENE_SELECT_MISSION_OBJECTIVE_Y);
                    this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD].texture->PreLoad();
                }
                FreeSceneOwned(this->groupPreviewDataQueue.Front());
                FreeSceneOwned(this->scenePreviewDataQueue.Front());
            }
            else
            {
                if (this->loadedGroupQueue.Size() == 1)
                {
                    g_AnmManager->LoadTexture(
                        &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD],
                        this->groupPreviewDataQueue.Front(), this->groupPreviewSizeQueue.Front(),
                        ANM_TEXTURE_FORMAT_A4R4G4B4, 0, ANM_TEXTURE_UPLOAD_EMBEDDED);
                    this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD].texture->PreLoad();
                }
                FreeSceneOwned(this->groupPreviewDataQueue.Front());
            }

            g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
            this->loadedGroupQueue.Pop();
            this->groupPreviewDataQueue.Pop();
            this->scenePreviewDataQueue.Pop();
            this->groupPreviewSizeQueue.Pop();
            this->scenePreviewSizeQueue.Pop();
            g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
            if (this->loadedGroupQueue.Size() == 0)
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_MISSION_CARD, SCENE_SELECT_ANM_REVEAL_ASSET);
        }
        else if (this->loadedSceneQueue.Size() != 0)
        {
            if (this->loadedSceneQueue.Size() == 1 && this->loadedSceneQueue.Front() >= 0)
            {
                g_ResultSaveData->LoadScenePreviewTexture(
                    this->sceneAnm, SCENE_SELECT_ANM_TEXTURE_BEST_SHOT, this->loadedSceneQueue.Front());
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT,
                                         SCENE_SELECT_ANM_DISMISS_BEST_SHOT_COMMENT);
                SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT);
                g_AnmManager->DrawTextCentered(
                    SCENE_MENU_VM(this->vmIds.values[SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT]),
                    SCENE_COMMENT_TEXT_COLOR, 0,
                    g_ResultSaveData->bestShotRecords[this->loadedSceneQueue.Front()].comment);
            }
            g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
            this->loadedSceneQueue.Pop();
            g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
            this->UpdateSelectedSceneDetails();
        }
    }

    switch (this->state)
    {
    default:
        goto update_preview_text;
    case SCENE_SELECT_STATE_INITIALIZE:
    {
        g_Supervisor.StopReplayScan();
        g_Supervisor.textAnm->textures[0].Clear();
        FrontEndResetTimer(&this->stateTimer);
        this->groupCursor.Push();

        if (g_ResultSaveData->FindHighestUnlockedSceneGroup() <
            SCENE_SELECT_FIRST_PAGE_GROUPS - 1)
        {
            this->groupCursor.count = SCENE_SELECT_FIRST_PAGE_GROUPS;
        }
        else if (g_ResultSaveData->FindHighestUnlockedSceneGroup() <
                 SCENE_SELECT_SECOND_PAGE_GROUPS - 1)
        {
            this->groupCursor.count = SCENE_SELECT_SECOND_PAGE_GROUPS;
        }
        else
        {
            this->groupCursor.SetCount(
                SCENE_GROUP_COUNT <= g_ResultSaveData->FindHighestUnlockedSceneGroup() + 2
                    ? SCENE_GROUP_COUNT : g_ResultSaveData->FindHighestUnlockedSceneGroup() + 2);
        }
        this->groupCursor.wraps = 1;
        this->state = SCENE_SELECT_STATE_ACTIVE;
        this->flagBits.sceneDetailsVisible = 1;
        this->selectedScoreEntryIndex = 0;

        for (i32 initialCursorIndex = 0; initialCursorIndex < SCENE_GROUP_COUNT;
             initialCursorIndex++)
        {
            this->sceneCursors[initialCursorIndex].SetCount(
                g_SceneGroupCounts[initialCursorIndex]);
            this->sceneCursors[initialCursorIndex].wraps = 1;
            this->sceneCursors[initialCursorIndex].Set(0);
        }
        this->groupCursor.Set(g_ResultSaveData->profile.lastSelectedGroup);
        this->sceneCursors[this->groupCursor.GetCurrent()].Set(
            g_ResultSaveData->profile.lastSelectedScene);

        g_SelectedScene =
            &g_SceneGroups[this->groupCursor.GetCurrent()]
                          [this->sceneCursors[this->groupCursor.GetCurrent()].GetCurrent()];
        this->selectedScoreEntryIndex = g_SelectedScene->scoreEntryIndex;

        SceneSelectCreateVm(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT);
        SceneSelectCreateVm(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_DIM_IN_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_ENTER_SUBMENU);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_HEADING);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER);
        if (this->groupCursor.GetCurrent() <= SCENE_EXTRA_GROUP)
        {
            SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_LEVEL_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + SCENE_SELECT_LARGE_LEVEL_ONE);
        }
        else
        {
            SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_SPECIAL_EDITION_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + (SCENE_SELECT_LARGE_LEVEL_ONE - (SCENE_EXTRA_GROUP + 1)));
        }
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW);
        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW, this->groupCursor.GetCurrent() != 0);
        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW,
            this->groupCursor.GetCurrent() != this->groupCursor.GetCount() - 1);

        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_CAPTION);
        SceneSelectCreateVm(this, SCENE_DETAIL_SCORE_CAPTION);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_PORTRAIT);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_DETAILS_BACKDROP);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_CONTROLS_HINT);

        for (i32 initialSceneIndex = 0;
             initialSceneIndex <
                 g_SceneGroupCounts[this->groupCursor.GetCurrent()];
             initialSceneIndex++)
        {
            SceneSelectCreateInitialSceneVm(this, initialSceneIndex);
        }

        WriteSceneQueueWord32(this->groupPreviewQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_PREVIEW_QUEUE_CAPACITY);
        WriteSceneQueueWord32(this->scenePreviewQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_PREVIEW_QUEUE_CAPACITY);
        WriteSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_LOAD_QUEUE_CAPACITY);
        WriteSceneQueueAddressWord(this->groupPreviewDataQueue.words[SCENE_QUEUE_CAPACITY_WORD].bits, SCENE_LOAD_QUEUE_CAPACITY);
        WriteSceneQueueWord32(this->groupPreviewSizeQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_LOAD_QUEUE_CAPACITY);
        WriteSceneQueueAddressWord(this->scenePreviewDataQueue.words[SCENE_QUEUE_CAPACITY_WORD].bits, SCENE_LOAD_QUEUE_CAPACITY);
        WriteSceneQueueWord32(this->scenePreviewSizeQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_LOAD_QUEUE_CAPACITY);
        WriteSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_LOAD_QUEUE_CAPACITY);
        WriteSceneQueueWord32(this->selectionQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_PREVIEW_QUEUE_CAPACITY);
        WriteSceneQueueWord32(this->loadedSceneQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, SCENE_LOAD_QUEUE_CAPACITY);
        this->flagBits.assetLoadStopRequested = 0;

        g_Supervisor.StartReplayScan(LoadSceneSelectionAssets, NULL);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_SHADE);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE);
        this->flagBits.previewPending = 1;
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_MISSION_CARD);
        SceneSelectCreateVm(this, SCENE_DETAIL_LEVEL_NUMBER);
        SceneSelectCreateVm(this, SCENE_DETAIL_LEVEL_SCENE_DASH);
        SceneSelectCreateVm(this, SCENE_DETAIL_SCENE_NUMBER);

        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_LEVEL_NUMBER]),
            (this->groupCursor.GetCurrent() >= SCENE_EXTRA_GROUP + 1
                 ? this->groupCursor.GetCurrent() - (SCENE_EXTRA_GROUP + 1)
                 : this->groupCursor.GetCurrent()) +
                SCENE_DETAIL_ORANGE_ONE);
        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_SCENE_NUMBER]),
            this->sceneCursors[this->groupCursor.GetCurrent()].GetCurrent() + SCENE_DETAIL_ORANGE_ONE);

        for (i32 initialVmIndex = 0; initialVmIndex < SCENE_DETAIL_CAPTURE_STRIP_COUNT; initialVmIndex++)
        {
            SceneSelectCreateVm(this, SCENE_DETAIL_MONTH_TENS + initialVmIndex);
        }
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_CAPTION);
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_UNIT);
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_100000);
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_10000);
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_1000);
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_100);
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_10);
        SceneSelectCreateVm(this, SCENE_DETAIL_ATTEMPTS_1);

        {
            AnmVm *backgroundVm =
                this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT].GetVm();
            if (g_ResultSaveData->IsSceneGroupUnlocked(
                    this->groupCursor.GetCurrent()) != 0)
            {
                backgroundVm->SetColor1Interpolation(
                    SCENE_GROUP_TINT_FRAMES, ANM_INTERP_LINEAR, backgroundVm->color1.color,
                    g_SceneGroupColors[this->groupCursor.GetCurrent()]);
            }
            else
            {
                backgroundVm->SetColor1Interpolation(
                    SCENE_GROUP_TINT_FRAMES, ANM_INTERP_LINEAR, backgroundVm->color1.color,
                    g_SceneLockedInitialColor);
            }
        }
        this->UpdateSelectedSceneDetails();
    }
    case SCENE_SELECT_STATE_ACTIVE:
        break;
    }

    if ((this->stateTimer.current < SCENE_SELECT_OPEN_FRAMES) != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if ((this->stateTimer.current == SCENE_SELECT_OPEN_FRAMES) != 0)
    {
        for (i32 initialSelectionIndex = 0;
             initialSelectionIndex <
                 g_SceneGroupCounts[this->groupCursor.GetCurrent()];
             initialSelectionIndex++)
        {
            if (this->sceneCursors[this->groupCursor.GetCurrent()].GetCurrent() ==
                initialSelectionIndex)
            {
                this->vmIds.SetInterrupt(
                    initialSelectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST, SCENE_ROW_HIGHLIGHT);
                this->vmIds.SetInterrupt(
                    initialSelectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST, SCENE_ROW_HIGHLIGHT);
                this->vmIds.SetInterrupt(
                    initialSelectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST, SCENE_ROW_HIGHLIGHT);
            }
            else
            {
                this->vmIds.SetInterrupt(
                    initialSelectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST, SCENE_ROW_DIM);
                this->vmIds.SetInterrupt(
                    initialSelectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST, SCENE_ROW_DIM);
                this->vmIds.SetInterrupt(
                    initialSelectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST, SCENE_ROW_DIM);
            }
        }
        this->RefreshSceneSelection(
            this->selectedScoreEntryIndex);
    }

    if (SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_S) != 0)
    {
        this->flagBits.showRates = 1 - this->flagBits.showRates;
    }

    if (SceneInputAnd(g_ControllerInputSlots[0].current, TH_BUTTON_SKIP) != 0)
    {
        SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_PORTRAIT])->drawEnabled = 0;
        SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER])->drawEnabled = 0;
        SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_DETAILS_BACKDROP])->drawEnabled = 0;
        if (this->previewTextVmIds[0].GetVm() != NULL)
        {
            this->previewTextVmIds[0].GetVm()->drawEnabled = 0;
        }
        if (this->previewTextVmIds[1].GetVm() != NULL)
        {
            this->previewTextVmIds[1].GetVm()->drawEnabled = 0;
        }
        if (this->previewTextVmIds[2].GetVm() != NULL)
        {
            this->previewTextVmIds[2].GetVm()->drawEnabled = 0;
        }
        this->flagBits.sceneDetailsVisible = 0;
    }
    else
    {
        SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_PORTRAIT])->drawEnabled = 1;
        SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER])->drawEnabled = 1;
        SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_DETAILS_BACKDROP])->drawEnabled = 1;
        if (this->previewTextVmIds[0].GetVm() != NULL)
        {
            this->previewTextVmIds[0].GetVm()->drawEnabled = 1;
        }
        if (this->previewTextVmIds[1].GetVm() != NULL)
        {
            this->previewTextVmIds[1].GetVm()->drawEnabled = 1;
        }
        if (this->previewTextVmIds[2].GetVm() != NULL)
        {
            this->previewTextVmIds[2].GetVm()->drawEnabled = 1;
        }
        this->flagBits.sceneDetailsVisible = 1;
    }

    if (SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_L) != 0 &&
        g_ResultSaveData->scoreEntries[this->selectedScoreEntryIndex]
                .recordHeader.magic != 0)
    {
        SceneSelectScoreFlagsAt(g_ResultSaveData, this->selectedScoreEntryIndex)
            ->bestShotLocked ^= 1;
    }

    this->groupCursor.SaveCurrent();
    groupDirection = 0;
    if (SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_LEFT) != 0)
    {
        this->groupCursor.Move(-1);
        groupDirection = -1;
    }
    if (SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_RIGHT) != 0)
    {
        this->groupCursor.Move(1);
        groupDirection = 1;
    }

    if (this->groupCursor.HasChanged())
    {
        g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
        g_AnmManager->MarkVmForDeletion(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LEVEL_LABEL]);
        g_AnmManager->MarkVmForDeletion(this->vmIds[SCENE_SELECT_ANM_SCRIPT_SPECIAL_EDITION_LABEL]);
        g_AnmManager->MarkVmForDeletion(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER);
        if (this->groupCursor.GetCurrent() <= SCENE_EXTRA_GROUP)
        {
            SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_LEVEL_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + SCENE_SELECT_LARGE_LEVEL_ONE);
        }
        else
        {
            SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_SPECIAL_EDITION_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + (SCENE_SELECT_LARGE_LEVEL_ONE - (SCENE_EXTRA_GROUP + 1)));
        }

        g_SelectedScene =
            &g_SceneGroups[this->groupCursor.GetCurrent()]
                          [ACTIVE_SCENE_CURSOR.GetCurrent()];
        this->selectedScoreEntryIndex = g_SelectedScene->scoreEntryIndex;

        for (i32 previousGroupIndex = 0;
             previousGroupIndex <
                 g_SceneGroupCounts[this->groupCursor.GetPrevious()];
             previousGroupIndex++)
        {
            this->vmIds.SetInterrupt(
                previousGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST,
                groupDirection <= 0 ? SCENE_ROW_SLIDE_OUT_RIGHT : SCENE_ROW_SLIDE_OUT_LEFT);
            this->vmIds.SetInterrupt(
                previousGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST,
                groupDirection <= 0 ? SCENE_ROW_SLIDE_OUT_RIGHT : SCENE_ROW_SLIDE_OUT_LEFT);
            this->vmIds.SetInterrupt(
                previousGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST,
                groupDirection <= 0 ? SCENE_ROW_SLIDE_OUT_RIGHT : SCENE_ROW_SLIDE_OUT_LEFT);
        }
        for (i32 newGroupIndex = 0;
             newGroupIndex < g_SceneGroupCounts[this->groupCursor.GetCurrent()];
             newGroupIndex++)
        {
            SceneSelectCreateNewGroupSceneVm(this, newGroupIndex, groupDirection);
        }

        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                 groupDirection <= 0 ? SCENE_SELECT_BEST_SHOT_SLIDE_OUT_RIGHT
                                                     : SCENE_SELECT_BEST_SHOT_SLIDE_OUT_LEFT);
        SceneSelectCreateVm(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE);
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                 SCENE_SELECT_BEST_SHOT_RESET_TINT);
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                 groupDirection > 0 ? SCENE_SELECT_BEST_SHOT_SLIDE_IN_FROM_RIGHT
                                                    : SCENE_SELECT_BEST_SHOT_SLIDE_IN_FROM_LEFT);
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_MISSION_CARD, SCENE_SELECT_ANM_HIDE_STALE_ASSET);
        this->stateTimer.Set(SCENE_SELECT_GROUP_SWITCH_FRAME);
        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_LEVEL_NUMBER]),
            (this->groupCursor.GetCurrent() >= SCENE_EXTRA_GROUP + 1
                 ? this->groupCursor.GetCurrent() - (SCENE_EXTRA_GROUP + 1)
                 : this->groupCursor.GetCurrent()) +
                SCENE_DETAIL_ORANGE_ONE);
        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_SCENE_NUMBER]),
            ACTIVE_SCENE_CURSOR.GetCurrent() + SCENE_DETAIL_ORANGE_ONE);
        this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
        this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_SCENE_DASH, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
        this->vmIds.SetInterrupt(SCENE_DETAIL_SCENE_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
        this->UpdateSelectedSceneDetails();
        g_ResultSaveData->profile.lastSelectedGroup =
            (i16)this->groupCursor.GetCurrent();
        g_ResultSaveData->profile.lastSelectedScene =
            (i16)ACTIVE_SCENE_CURSOR.GetCurrent();

        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW, this->groupCursor.GetCurrent() != 0);
        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW,
            this->groupCursor.GetCurrent() != this->groupCursor.GetCount() - 1);

        {
            AnmVm *backgroundVm =
                this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT].GetVm();
            if (g_ResultSaveData->IsSceneGroupUnlocked(
                    this->groupCursor.GetCurrent()) != 0)
            {
                backgroundVm->SetColor1Interpolation(
                    SCENE_GROUP_TINT_FRAMES, ANM_INTERP_LINEAR, backgroundVm->color1.color,
                    g_SceneGroupColors[this->groupCursor.GetCurrent()]);
            }
            else
            {
                backgroundVm->SetColor1Interpolation(
                    SCENE_GROUP_TINT_FRAMES, ANM_INTERP_LINEAR, backgroundVm->color1.color,
                    g_SceneGroupColors[SCENE_GROUP_COUNT - 1]);
            }
        }
    }
    else
    {
        if (g_ResultSaveData->IsSceneGroupUnlocked(
                this->groupCursor.GetCurrent()) != 0)
        {
            ACTIVE_SCENE_CURSOR.SaveCurrent();
            if ((u16)(SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_UP) != 0 ||
                      (g_ControllerInputSlots[0].repeat & ScenePreviousInputMask()) != 0) != 0)
            {
                ACTIVE_SCENE_CURSOR.Move(-1);
            }
            if ((u16)(SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_DOWN) != 0 ||
                      (g_ControllerInputSlots[0].repeat & SceneNextInputMask()) != 0) != 0)
            {
                ACTIVE_SCENE_CURSOR.Move(1);
            }

            if (ACTIVE_SCENE_CURSOR.HasChanged())
            {
                g_SelectedScene =
                    &g_SceneGroups[this->groupCursor.GetCurrent()]
                                  [ACTIVE_SCENE_CURSOR.GetCurrent()];
                this->selectedScoreEntryIndex =
                    g_SelectedScene->scoreEntryIndex;
                for (i32 selectionIndex = 0;
                     selectionIndex <
                         g_SceneGroupCounts[this->groupCursor.GetCurrent()];
                     selectionIndex++)
                {
                    if (ACTIVE_SCENE_CURSOR.GetCurrent() == selectionIndex)
                    {
                        this->vmIds.SetInterrupt(
                            selectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST, SCENE_ROW_HIGHLIGHT);
                        this->vmIds.SetInterrupt(
                            selectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST, SCENE_ROW_HIGHLIGHT);
                        this->vmIds.SetInterrupt(
                            selectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST, SCENE_ROW_HIGHLIGHT);
                    }
                    else
                    {
                        this->vmIds.SetInterrupt(
                            selectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST, SCENE_ROW_DIM);
                        this->vmIds.SetInterrupt(
                            selectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST, SCENE_ROW_DIM);
                        this->vmIds.SetInterrupt(
                            selectionIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST, SCENE_ROW_DIM);
                    }
                }
                g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
                this->RefreshSceneSelection(
                    this->selectedScoreEntryIndex);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                         SCENE_SELECT_BEST_SHOT_RESET_TINT);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_MISSION_CARD, SCENE_SELECT_ANM_HIDE_STALE_ASSET);
                this->sceneAnm->SetSprite(
                    SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_LEVEL_NUMBER]),
                    (this->groupCursor.GetCurrent() >= SCENE_EXTRA_GROUP + 1
                         ? this->groupCursor.GetCurrent() - (SCENE_EXTRA_GROUP + 1)
                         : this->groupCursor.GetCurrent()) +
                        SCENE_DETAIL_ORANGE_ONE);
                this->sceneAnm->SetSprite(
                    SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_SCENE_NUMBER]),
                    ACTIVE_SCENE_CURSOR.GetCurrent() + SCENE_DETAIL_ORANGE_ONE);
                this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
                this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_SCENE_DASH, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
                this->vmIds.SetInterrupt(SCENE_DETAIL_SCENE_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
                this->UpdateSelectedSceneDetails();
                g_ResultSaveData->profile.lastSelectedScene =
                    (i16)ACTIVE_SCENE_CURSOR.GetCurrent();
                goto update_preview_text;
            }

            if (SceneInputAnd(g_ControllerInputSlots[0].pressed, (u16)TH_BUTTON_MENU_CONFIRM) != 0)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                g_SelectedScene =
                    &g_SceneGroups[this->groupCursor.GetCurrent()]
                                  [ACTIVE_SCENE_CURSOR.GetCurrent()];
                this->requestedState = FRONT_END_REQUESTED_STATE_START_GAME;
                this->state = SCENE_SELECT_STATE_INITIALIZE;
                FrontEndResetTimer(&this->stateTimer);
                this->flagBits.assetLoadStopRequested = 1;
                g_Supervisor.replayScanWorker.RequestExit();
                g_AnmManager->MarkVmForDeletion(
                    this->previewTextVmIds[0]);
                g_AnmManager->MarkVmForDeletion(
                    this->previewTextVmIds[1]);
                g_AnmManager->MarkVmForDeletion(
                    this->previewTextVmIds[2]);
                i32 selected = ACTIVE_SCENE_CURSOR.GetCurrent();
                this->vmIds.SetInterrupt(
                    selected * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST, SCENE_ROW_FLASH_ON_START);
                this->vmIds.SetInterrupt(
                    selected * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST, SCENE_ROW_FLASH_ON_START);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_HEADING, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_LEVEL_LABEL, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_SPECIAL_EDITION_LABEL, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_CAPTION, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT, SCENE_SELECT_ANM_DISMISS_DETAIL);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER, SCENE_SELECT_ANM_DISMISS_DETAIL);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_DETAILS_BACKDROP, SCENE_SELECT_ANM_DISMISS_DETAIL);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_CONTROLS_HINT, SCENE_SELECT_ANM_DISMISS_HEADING);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_SHADE,
                                         SCENE_SELECT_ANM_DISMISS_BEST_SHOT_IMAGE);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                         SCENE_SELECT_ANM_DISMISS_BEST_SHOT_IMAGE);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_MISSION_CARD, SCENE_SELECT_ANM_DISMISS_DETAIL);
                this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_NUMBER, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_SCENE_DASH, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_SCENE_NUMBER, SCENE_DETAIL_DISMISS);
                for (i32 gameExitVmIndex = 0; gameExitVmIndex < SCENE_DETAIL_CAPTURE_STRIP_COUNT;
                     gameExitVmIndex++)
                {
                    this->vmIds.SetInterrupt(SCENE_DETAIL_MONTH_TENS + gameExitVmIndex, SCENE_DETAIL_DISMISS);
                }
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_CAPTION, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_UNIT, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_100000, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_10000, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_1000, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_100, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_10, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_1, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_DETAIL_SCORE_CAPTION, SCENE_DETAIL_DISMISS);
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT,
                                         SCENE_SELECT_ANM_DISMISS_BEST_SHOT_COMMENT);
                SceneSelectClearPreviewVm(this);
                return CHAIN_CALLBACK_RESULT_CONTINUE;
            }
        }

        if (SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_MENU_CANCEL) != 0)
        {
            this->flagBits.assetLoadStopRequested = 1;
            g_SelectedScene =
                &g_SceneGroups[this->groupCursor.GetCurrent()]
                              [this->sceneCursors[this->groupCursor.GetCurrent()]
                                   .GetCurrent()];
            this->groupCursor.Pop();
            this->requestedState = FRONT_END_REQUESTED_STATE_MAIN_MENU;
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
            SceneSelectCreateVm(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT);
            SceneSelectCreateVm(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_HEADING, SCENE_SELECT_ANM_DISMISS_HEADING);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW, SCENE_SELECT_ANM_DISMISS_HEADING);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW, SCENE_SELECT_ANM_DISMISS_HEADING);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_LEVEL_LABEL, SCENE_SELECT_ANM_DISMISS_HEADING);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_SPECIAL_EDITION_LABEL, SCENE_SELECT_ANM_DISMISS_HEADING);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER, SCENE_SELECT_ANM_DISMISS_HEADING);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_CAPTION, SCENE_SELECT_ANM_DISMISS_HEADING);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT, SCENE_SELECT_ANM_DISMISS_DETAIL);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER, SCENE_SELECT_ANM_DISMISS_DETAIL);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_DETAILS_BACKDROP, SCENE_SELECT_ANM_DISMISS_DETAIL);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_CONTROLS_HINT, SCENE_SELECT_ANM_DISMISS_HEADING);
            for (i32 menuExitSceneIndex = 0; menuExitSceneIndex < SCENE_ROW_COUNT;
                 menuExitSceneIndex++)
            {
                this->vmIds.SetInterrupt(
                    menuExitSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST, SCENE_ROW_DISMISS);
                this->vmIds.SetInterrupt(
                    menuExitSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST, SCENE_ROW_DISMISS);
                this->vmIds.SetInterrupt(
                    menuExitSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_SCORED_MARK_FIRST, SCENE_ROW_DISMISS);
            }
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_SHADE,
                                     SCENE_SELECT_ANM_DISMISS_BEST_SHOT_IMAGE);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                     SCENE_SELECT_ANM_DISMISS_BEST_SHOT_IMAGE);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_MISSION_CARD, SCENE_SELECT_ANM_DISMISS_DETAIL);
            this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_NUMBER, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_SCENE_DASH, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_SCENE_NUMBER, SCENE_DETAIL_DISMISS);
            for (i32 menuExitVmIndex = 0; menuExitVmIndex < SCENE_DETAIL_CAPTURE_STRIP_COUNT;
                 menuExitVmIndex++)
            {
                this->vmIds.SetInterrupt(SCENE_DETAIL_MONTH_TENS + menuExitVmIndex, SCENE_DETAIL_DISMISS);
            }
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_CAPTION, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_UNIT, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_100000, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_10000, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_1000, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_100, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_10, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_ATTEMPTS_1, SCENE_DETAIL_DISMISS);
            this->vmIds.SetInterrupt(SCENE_DETAIL_SCORE_CAPTION, SCENE_DETAIL_DISMISS);
            g_AnmManager->SetInterrupt(this->previewTextVmIds[0], TEXT_ANM_SCENE_PREVIEW_FADE_OUT);
            g_AnmManager->SetInterrupt(this->previewTextVmIds[1], TEXT_ANM_SCENE_PREVIEW_FADE_OUT);
            g_AnmManager->SetInterrupt(this->previewTextVmIds[2], TEXT_ANM_SCENE_PREVIEW_FADE_OUT);
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT,
                                     SCENE_SELECT_ANM_DISMISS_BEST_SHOT_COMMENT);
            SceneSelectClearPreviewVm(this);
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
    }
update_preview_text:
    if (this->selectionQueue.Size() != 0 ||
        this->loadedSceneQueue.Size() != 0)
    {
        if (this->flagBits.previewPending == 0)
        {
            this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                     SCENE_SELECT_BEST_SHOT_WAIT_FOR_PREVIEW);
            this->flagBits.previewPending = 1;
        }
    }
    else
    {
        if (this->flagBits.previewPending != 0)
        {
            AnmVm *previewVm =
                SCENE_MENU_VM(this->vmIds.values[SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE]);
            if (g_ResultSaveData->bestShotRecords[
                    this->selectedScoreEntryIndex].componentsLoaded != 0)
            {
                previewVm->loadedSprite->uvEnd.x =
                    (f32)g_ResultSaveData->bestShotRecords[
                        this->selectedScoreEntryIndex].width /
                    SCENE_BEST_SHOT_TEXTURE_SIZE;
                previewVm->loadedSprite->uvEnd.y =
                    (f32)g_ResultSaveData->bestShotRecords[
                        this->selectedScoreEntryIndex].height /
                    SCENE_BEST_SHOT_TEXTURE_SIZE;
                previewVm->spriteSize.x =
                    (f32)g_ResultSaveData->bestShotRecords[
                        this->selectedScoreEntryIndex].width;
                previewVm->spriteSize.y =
                    (f32)g_ResultSaveData->bestShotRecords[
                        this->selectedScoreEntryIndex].height;
                previewVm->drawEnabled = 1;
            }
            else
            {
                previewVm->drawEnabled = 0;
            }
            g_AnmManager->SetInterrupt(this->vmIds.values[SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE],
                                       SCENE_SELECT_BEST_SHOT_REVEAL_PREVIEW);
            this->flagBits.previewPending = 0;
        }
    }

    this->BuildScenePreviewText();
    return CHAIN_CALLBACK_RESULT_CONTINUE;
#undef ACTIVE_SCENE_CURSOR
}

#undef SET_SCENE_VM_VISIBILITY
#undef SCENE_MENU_VM

} // namespace th095
