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

// The last group and a transition into any locked group share the word
// at 0x004A588C. Initial entry into a locked group uses a separate tint.
u32 g_SceneGroupColors[SCENE_GROUP_COUNT] = {
    0xffffc0c0, 0xffc0d0ff, 0xffbfffff, 0xffffffc0,
    0xffffc0c0, 0xffc0ffd0, 0xffffb0b0, 0xffe0c0ff,
    0xffffc0e0, 0xffffb0ff, 0xff808080, 0xff8080ff};
u32 g_SceneLockedInitialColor = 0xffffffff;

/*
 * The target keeps these eighteen simultaneously live values in one
 * contiguous shallow stack band (EBP-48h through EBP-4).  Reverse field
 * order reflects the downward-growing x86 frame while retaining semantic
 * names at each use site.
 */
struct SceneSelectShallowLocals
{
    void *pendingSecondaryFree;
    void *pendingPrimaryFree;
    AnmVm *previewVm;
    i32 menuExitVmIndex;
    i32 menuExitSceneIndex;
    i32 gameExitVmIndex;
    i32 selected;
    i32 selectionIndex;
    AnmVm *transitionGroupVm;
    i32 newGroupIndex;
    i32 previousGroupIndex;
    i32 initialSelectionIndex;
    AnmVm *initialGroupVm;
    i32 initialVmIndex;
    i32 initialSceneIndex;
    i32 initialCursorIndex;
    i32 groupDirection;
    i32 i;
};

/*
 * Queue paths intentionally keep their pointer/value pairs as independent
 * semantic locals.  Stock VC7.1 identifier buckets reproduce the target
 * physical order; a single 92-byte aggregate creates a non-target alignment
 * hole before the shallow selector locals.
 */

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

static __forceinline i32 SceneQueueSize(const SceneValueQueue *queue)
{
    return ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value);
}

static __forceinline i32 SceneQueueFront(const SceneValueQueue *queue)
{
    if (ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
    {
        AcquireSceneQueuePayload();
        return ReadSceneQueueWord32(queue->words[0].value);
    }
    return 0;
}

template <typename Queue>
static __forceinline void SceneSelectQueuePopPhase(Queue *queue)
{
    u32 compilerStorage;
    queue->Pop();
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

static __forceinline void SceneSelectInitialTimerViewPhase(FrontEndController *view)
{
    u8 compilerStorage[4];
    FrontEndResetTimer(&view->stateTimer);
}

static __forceinline i32 SceneSelectInitialSelectionGroupPhase(
    FrontEndController *view)
{
    u8 compilerStorage[0x10];
    return view->groupCursor.GetCurrent();
}

static __forceinline i32 SceneSelectPostTransitionGroupPhase(
    FrontEndController *view)
{
    u8 compilerStorage[0x10];
    return view->groupCursor.GetCurrent();
}

static __forceinline void SceneSelectClearPreviewVmPhase(FrontEndController *view)
{
    AnmVmIdStorage clearedVmId = {0};
    view->vmIds.values[SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT] = clearedVmId;
}

static __forceinline void SceneSelectCreateIndexedVm(
    FrontEndController *view, i32 vmIndex)
{
    view->vmIds[vmIndex] = view->sceneAnm->CreateVm(vmIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

static __forceinline void SceneSelectInitialSceneVmPhase(FrontEndController *view, i32 initialSceneIndex)
{
    SceneSelectCreateIndexedVm(
        view, initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST);
    SceneSelectCreateIndexedVm(
        view, initialSceneIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST);
    SceneSelectCreateIndexedVm(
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

static __forceinline void SceneSelectInitialVmCreatePhase(FrontEndController *view, i32 initialVmIndex)
{
    SceneSelectCreateIndexedVm(view, SCENE_DETAIL_MONTH_TENS + initialVmIndex);
}

static __forceinline void SceneSelectNewGroupSceneVmPhase(FrontEndController *view, i32 newGroupIndex, i32 groupDirection)
{
    SceneSelectCreateIndexedVm(
        view, newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_CAPTION_FIRST);
    SceneSelectCreateIndexedVm(
        view, newGroupIndex * SCENE_ROW_SCRIPT_STRIDE + SCENE_ROW_NUMBER_FIRST);
    SceneSelectCreateIndexedVm(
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

static __forceinline void SceneSelectCreateVmAt(FrontEndController *view, i32 vmIndex)
{
    view->vmIds[vmIndex] = view->sceneAnm->CreateVm(vmIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

static __forceinline SceneScoreRecordFlagBits *SceneSelectScoreFlagsAt(
    ResultSaveData *saveData, i32 scoreIndex)
{
    return &saveData->scoreEntries[scoreIndex].flagBits;
}

static __forceinline i32 SceneSelectDrainedQueueSizePhase(SceneValueQueue *queue)
{
    u8 compilerStorage[4];
    return queue->Size();
}

#define loadedSceneSize0 resultDrawBacking157
#define loadedSceneSize1 resultDrawBacking153
#define loadedSceneConditionQueue resultDrawBacking146
#define loadedSceneConditionValue resultDrawBacking142
#define loadedSceneLoadQueue resultDrawBacking096
#define loadedSceneLoadValue resultDrawBacking092
static __forceinline void SceneSelectProcessLoadedSceneQueue(
    FrontEndController *view)
{
    i32 loadedSceneLoadValue;
    SceneValueQueue *loadedSceneLoadQueue;
    i32 loadedSceneConditionValue;
    SceneValueQueue *loadedSceneConditionQueue;
    i32 loadedSceneSize1;
    i32 loadedSceneSize0;
    loadedSceneSize0 = ReadSceneQueueWord32(view->loadedSceneQueue.words[SCENE_QUEUE_COUNT_WORD].value);
    if (loadedSceneSize0 != 0)
    {
        loadedSceneSize1 = ReadSceneQueueWord32(view->loadedSceneQueue.words[SCENE_QUEUE_COUNT_WORD].value);
        if (loadedSceneSize1 == 1)
        {
            loadedSceneConditionQueue = &view->loadedSceneQueue;
            if (ReadSceneQueueWord32(loadedSceneConditionQueue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
            {
                AcquireSceneQueuePayload();
                loadedSceneConditionValue = ReadSceneQueueWord32(loadedSceneConditionQueue->words[0].value);
            }
            else
                loadedSceneConditionValue = 0;
            if (loadedSceneConditionValue >= 0)
            {
                loadedSceneLoadQueue = &view->loadedSceneQueue;
                if (ReadSceneQueueWord32(loadedSceneLoadQueue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
                {
                    AcquireSceneQueuePayload();
                    loadedSceneLoadValue = ReadSceneQueueWord32(loadedSceneLoadQueue->words[0].value);
                }
                else
                    loadedSceneLoadValue = 0;
                // The exact scene update still uses the older ANM method
                // declarations. The preview consumes the actual loaded ANM.
                g_ResultSaveData->LoadScenePreviewTexture(
                    view->sceneAnm,
                    SCENE_SELECT_ANM_TEXTURE_BEST_SHOT, loadedSceneLoadValue);
                view->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT,
                                         SCENE_SELECT_ANM_DISMISS_BEST_SHOT_COMMENT);
                SceneSelectCreateVmAt(view, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT);
                g_AnmManager->DrawTextCentered(
                    SCENE_MENU_VM(view->vmIds.values[SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT]),
                    0x00efcfcf, 0,
                    g_ResultSaveData->bestShotRecords[
                        (&view->loadedSceneQueue)->Front()].comment);
            }
        }
        g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
        view->loadedSceneQueue.Pop();
        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
        view->UpdateSelectedSceneDetails();
    }
}
#undef loadedSceneSize0
#undef loadedSceneSize1
#undef loadedSceneConditionQueue
#undef loadedSceneConditionValue
#undef loadedSceneLoadQueue
#undef loadedSceneLoadValue

#define loadedGroupSize0 resultDrawBacking157
#define loadedGroupFrontQueue resultDrawBacking153
#define loadedGroupFrontValue resultDrawBacking146
#define loadedGroupSize1 resultDrawBacking142
#define groupPreviewSizePositiveQueue resultDrawBacking096
#define groupPreviewSizePositiveValue resultDrawBacking092
#define groupPreviewDataPositiveQueue resultDrawBacking026
#define groupPreviewDataPositiveValue resultDrawBacking022
#define scenePreviewSizePositiveQueue resultDrawBacking139
#define scenePreviewSizePositiveValue resultDrawBacking135
#define scenePreviewDataPositiveQueue resultDrawBacking131
#define scenePreviewDataPositiveValue resultDrawBacking119
#define groupPreviewDataPositiveFreeQueue resultDrawBacking115
#define groupPreviewDataPositiveFreeValue resultDrawBacking111
#define scenePreviewDataPositiveFreeQueue resultDrawBacking089
#define scenePreviewDataPositiveFreeValue resultDrawBacking085
#define loadedGroupNegativeSize resultDrawBacking081
#define groupPreviewSizeNegativeQueue resultDrawBacking017
#define groupPreviewSizeNegativeValue resultDrawBacking013
#define groupPreviewDataNegativeQueue resultDrawBacking127
#define groupPreviewDataNegativeValue resultDrawBacking123
#define groupPreviewDataNegativeFreeQueue resultDrawBacking107
#define groupPreviewDataNegativeFreeValue resultDrawBacking103
ChainCallbackResult FrontEndController::UpdateSceneSelect()
{
#define activeSceneCursor                                                   \
    (this->sceneCursors[this->groupCursor.GetCurrent()])
    SceneSelectShallowLocals shallow;
#define i shallow.i
#define groupDirection shallow.groupDirection
#define initialCursorIndex shallow.initialCursorIndex
#define initialSceneIndex shallow.initialSceneIndex
#define initialVmIndex shallow.initialVmIndex
#define initialGroupVm shallow.initialGroupVm
#define initialSelectionIndex shallow.initialSelectionIndex
#define previousGroupIndex shallow.previousGroupIndex
#define newGroupIndex shallow.newGroupIndex
#define transitionGroupVm shallow.transitionGroupVm
#define selectionIndex shallow.selectionIndex
#define selected shallow.selected
#define gameExitVmIndex shallow.gameExitVmIndex
#define menuExitSceneIndex shallow.menuExitSceneIndex
#define menuExitVmIndex shallow.menuExitVmIndex
#define previewVm shallow.previewVm
#define pendingPrimaryFree shallow.pendingPrimaryFree
#define pendingSecondaryFree shallow.pendingSecondaryFree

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
        pendingPrimaryFree = this->pendingTextures.primaryData[0];
        free(pendingPrimaryFree);
        this->pendingTextures.primaryData[0] = 0;
        pendingSecondaryFree = this->pendingTextures.secondaryData[0];
        free(pendingSecondaryFree);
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
        u8 *groupPreviewDataNegativeFreeValue;
        ScenePreviewDataQueue *groupPreviewDataNegativeFreeQueue;
        u8 *groupPreviewDataNegativeValue;
        ScenePreviewDataQueue *groupPreviewDataNegativeQueue;
        i32 groupPreviewSizeNegativeValue;
        SceneValueQueue *groupPreviewSizeNegativeQueue;
        i32 loadedGroupNegativeSize;
        u8 *scenePreviewDataPositiveFreeValue;
        ScenePreviewDataQueue *scenePreviewDataPositiveFreeQueue;
        u8 *groupPreviewDataPositiveFreeValue;
        ScenePreviewDataQueue *groupPreviewDataPositiveFreeQueue;
        u8 *scenePreviewDataPositiveValue;
        ScenePreviewDataQueue *scenePreviewDataPositiveQueue;
        i32 scenePreviewSizePositiveValue;
        SceneValueQueue *scenePreviewSizePositiveQueue;
        u8 *groupPreviewDataPositiveValue;
        ScenePreviewDataQueue *groupPreviewDataPositiveQueue;
        i32 groupPreviewSizePositiveValue;
        SceneValueQueue *groupPreviewSizePositiveQueue;
        i32 loadedGroupSize1;
        i32 loadedGroupFrontValue;
        SceneValueQueue *loadedGroupFrontQueue;
        i32 loadedGroupSize0;
        loadedGroupSize0 = ReadSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_COUNT_WORD].value);
        if (loadedGroupSize0 != 0)
        {
            loadedGroupFrontQueue = &this->loadedGroupQueue;
            if (ReadSceneQueueWord32(loadedGroupFrontQueue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
            {
                AcquireSceneQueuePayload();
                loadedGroupFrontValue =
                    ReadSceneQueueWord32(loadedGroupFrontQueue->words[0].value);
            }
            else
            {
                loadedGroupFrontValue = 0;
            }
            if (loadedGroupFrontValue >= 0)
            {
                loadedGroupSize1 =
                    ReadSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_COUNT_WORD].value);
                if (loadedGroupSize1 == 1)
                {
                    groupPreviewSizePositiveQueue =
                        &this->groupPreviewSizeQueue;
                    if (ReadSceneQueueWord32(groupPreviewSizePositiveQueue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
                    {
                        AcquireSceneQueuePayload();
                        groupPreviewSizePositiveValue =
                            ReadSceneQueueWord32(groupPreviewSizePositiveQueue
                                ->words[0].value);
                    }
                    else
                    {
                        groupPreviewSizePositiveValue = 0;
                    }
                    groupPreviewDataPositiveQueue =
                        &this->groupPreviewDataQueue;
                    if (static_cast<i32>(ReadSceneQueueAddressWord(groupPreviewDataPositiveQueue->words[SCENE_QUEUE_COUNT_WORD].bits)) > 0)
                    {
                        AcquireSceneQueuePayload();
                        groupPreviewDataPositiveValue =
                            reinterpret_cast<u8 *>(ReadSceneQueueAddressWord(groupPreviewDataPositiveQueue->words[0].bits));
                    }
                    else
                    {
                        groupPreviewDataPositiveValue = 0;
                    }
                    g_AnmManager->LoadTexture(
                        &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD],
                        groupPreviewDataPositiveValue,
                        groupPreviewSizePositiveValue,
                        ANM_TEXTURE_FORMAT_A4R4G4B4, 0, ANM_TEXTURE_UPLOAD_EMBEDDED);

                    scenePreviewSizePositiveQueue =
                        &this->scenePreviewSizeQueue;
                    if (ReadSceneQueueWord32(scenePreviewSizePositiveQueue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
                    {
                        AcquireSceneQueuePayload();
                        scenePreviewSizePositiveValue =
                            ReadSceneQueueWord32(scenePreviewSizePositiveQueue
                                ->words[0].value);
                    }
                    else
                    {
                        scenePreviewSizePositiveValue = 0;
                    }
                    scenePreviewDataPositiveQueue =
                        &this->scenePreviewDataQueue;
                    if (static_cast<i32>(ReadSceneQueueAddressWord(scenePreviewDataPositiveQueue->words[SCENE_QUEUE_COUNT_WORD].bits)) > 0)
                    {
                        AcquireSceneQueuePayload();
                        scenePreviewDataPositiveValue =
                            reinterpret_cast<u8 *>(ReadSceneQueueAddressWord(scenePreviewDataPositiveQueue->words[0].bits));
                    }
                    else
                    {
                        scenePreviewDataPositiveValue = 0;
                    }
                    g_AnmManager->LoadTextureRegion(
                        &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD],
                        scenePreviewDataPositiveValue,
                        scenePreviewSizePositiveValue,
                        ANM_TEXTURE_FORMAT_A4R4G4B4, 0, ANM_TEXTURE_UPLOAD_EMBEDDED,
                        SCENE_SELECT_MISSION_OBJECTIVE_Y);
                    this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD].texture->PreLoad();
                }

                groupPreviewDataPositiveFreeQueue =
                    &this->groupPreviewDataQueue;
                if (static_cast<i32>(ReadSceneQueueAddressWord(groupPreviewDataPositiveFreeQueue->words[SCENE_QUEUE_COUNT_WORD].bits)) > 0)
                {
                    AcquireSceneQueuePayload();
                    groupPreviewDataPositiveFreeValue =
                        reinterpret_cast<u8 *>(ReadSceneQueueAddressWord(groupPreviewDataPositiveFreeQueue->words[0].bits));
                }
                else
                {
                    groupPreviewDataPositiveFreeValue = 0;
                }
                FreeSceneOwned(groupPreviewDataPositiveFreeValue);

                scenePreviewDataPositiveFreeQueue =
                    &this->scenePreviewDataQueue;
                if (static_cast<i32>(ReadSceneQueueAddressWord(scenePreviewDataPositiveFreeQueue->words[SCENE_QUEUE_COUNT_WORD].bits)) > 0)
                {
                    AcquireSceneQueuePayload();
                    scenePreviewDataPositiveFreeValue =
                        reinterpret_cast<u8 *>(ReadSceneQueueAddressWord(scenePreviewDataPositiveFreeQueue->words[0].bits));
                }
                else
                {
                    scenePreviewDataPositiveFreeValue = 0;
                }
                FreeSceneOwned(scenePreviewDataPositiveFreeValue);
            }
            else
            {
                loadedGroupNegativeSize =
                    ReadSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_COUNT_WORD].value);
                if (loadedGroupNegativeSize == 1)
                {
                    groupPreviewSizeNegativeQueue =
                        &this->groupPreviewSizeQueue;
                    if (ReadSceneQueueWord32(groupPreviewSizeNegativeQueue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
                    {
                        AcquireSceneQueuePayload();
                        groupPreviewSizeNegativeValue =
                            ReadSceneQueueWord32(groupPreviewSizeNegativeQueue
                                ->words[0].value);
                    }
                    else
                    {
                        groupPreviewSizeNegativeValue = 0;
                    }
                    groupPreviewDataNegativeQueue =
                        &this->groupPreviewDataQueue;
                    if (static_cast<i32>(ReadSceneQueueAddressWord(groupPreviewDataNegativeQueue->words[SCENE_QUEUE_COUNT_WORD].bits)) > 0)
                    {
                        AcquireSceneQueuePayload();
                        groupPreviewDataNegativeValue =
                            reinterpret_cast<u8 *>(ReadSceneQueueAddressWord(groupPreviewDataNegativeQueue->words[0].bits));
                    }
                    else
                    {
                        groupPreviewDataNegativeValue = 0;
                    }
                    g_AnmManager->LoadTexture(
                        &this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD],
                        groupPreviewDataNegativeValue,
                        groupPreviewSizeNegativeValue,
                        ANM_TEXTURE_FORMAT_A4R4G4B4, 0, ANM_TEXTURE_UPLOAD_EMBEDDED);
                    this->sceneAnm->textures[SCENE_SELECT_ANM_TEXTURE_MISSION_CARD].texture->PreLoad();
                }

                groupPreviewDataNegativeFreeQueue =
                    &this->groupPreviewDataQueue;
                if (static_cast<i32>(ReadSceneQueueAddressWord(groupPreviewDataNegativeFreeQueue->words[SCENE_QUEUE_COUNT_WORD].bits)) > 0)
                {
                    AcquireSceneQueuePayload();
                    groupPreviewDataNegativeFreeValue =
                        reinterpret_cast<u8 *>(ReadSceneQueueAddressWord(groupPreviewDataNegativeFreeQueue->words[0].bits));
                }
                else
                {
                    groupPreviewDataNegativeFreeValue = 0;
                }
                FreeSceneOwned(groupPreviewDataNegativeFreeValue);
            }

            g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
            this->loadedGroupQueue.Pop();
            SceneSelectQueuePopPhase(&this->groupPreviewDataQueue);
            SceneSelectQueuePopPhase(&this->scenePreviewDataQueue);
            SceneSelectQueuePopPhase(&this->groupPreviewSizeQueue);
            SceneSelectQueuePopPhase(&this->scenePreviewSizeQueue);
            g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
            if (SceneSelectDrainedQueueSizePhase(&this->loadedGroupQueue) == 0)
                this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_MISSION_CARD, SCENE_SELECT_ANM_REVEAL_ASSET);
        }
        else
        {
            SceneSelectProcessLoadedSceneQueue(this);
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
        SceneSelectInitialTimerViewPhase(this);
        this->groupCursor.Push();

        if (g_ResultSaveData->FindHighestUnlockedSceneGroup() < 2)
        {
            this->groupCursor.count = 3;
        }
        else if (g_ResultSaveData->FindHighestUnlockedSceneGroup() < 5)
        {
            this->groupCursor.count = 6;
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

        for (initialCursorIndex = 0; initialCursorIndex < SCENE_GROUP_COUNT;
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

        SceneSelectCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT);
        SceneSelectCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_DIM_IN_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_ENTER_SUBMENU);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_HEADING);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER);
        if (this->groupCursor.GetCurrent() <= SCENE_EXTRA_GROUP)
        {
            SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_LEVEL_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + SCENE_SELECT_LARGE_LEVEL_ONE);
        }
        else
        {
            SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_SPECIAL_EDITION_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + (SCENE_SELECT_LARGE_LEVEL_ONE - (SCENE_EXTRA_GROUP + 1)));
        }
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW);
        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW, this->groupCursor.GetCurrent() != 0);
        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW,
            this->groupCursor.GetCurrent() != this->groupCursor.GetCount() - 1);

        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_CAPTION);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_SCORE_CAPTION);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_PORTRAIT);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_DETAILS_BACKDROP);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_CONTROLS_HINT);

        for (initialSceneIndex = 0;
             initialSceneIndex <
                 g_SceneGroupCounts[this->groupCursor.GetCurrent()];
             initialSceneIndex++)
        {
            SceneSelectInitialSceneVmPhase(this, initialSceneIndex);
        }

        WriteSceneQueueWord32(this->groupPreviewQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 5);
        WriteSceneQueueWord32(this->scenePreviewQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 5);
        WriteSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 16);
        WriteSceneQueueAddressWord(this->groupPreviewDataQueue.words[SCENE_QUEUE_CAPACITY_WORD].bits, 16);
        WriteSceneQueueWord32(this->groupPreviewSizeQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 16);
        WriteSceneQueueAddressWord(this->scenePreviewDataQueue.words[SCENE_QUEUE_CAPACITY_WORD].bits, 16);
        WriteSceneQueueWord32(this->scenePreviewSizeQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 16);
        WriteSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 16);
        WriteSceneQueueWord32(this->selectionQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 5);
        WriteSceneQueueWord32(this->loadedSceneQueue.words[SCENE_QUEUE_CAPACITY_WORD].value, 16);
        this->flagBits.assetLoadStopRequested = 0;

        g_Supervisor.StartReplayScan(LoadSceneSelectionAssets, NULL);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_SHADE);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE);
        this->flagBits.previewPending = 1;
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_MISSION_CARD);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_LEVEL_NUMBER);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_LEVEL_SCENE_DASH);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_SCENE_NUMBER);

        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_LEVEL_NUMBER]),
            (this->groupCursor.GetCurrent() >= SCENE_EXTRA_GROUP + 1
                 ? this->groupCursor.GetCurrent() - (SCENE_EXTRA_GROUP + 1)
                 : this->groupCursor.GetCurrent()) +
                SCENE_DETAIL_ORANGE_ONE);
        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_SCENE_NUMBER]),
            this->sceneCursors[this->groupCursor.GetCurrent()].GetCurrent() + SCENE_DETAIL_ORANGE_ONE);

        for (initialVmIndex = 0; initialVmIndex < SCENE_DETAIL_CAPTURE_STRIP_COUNT; initialVmIndex++)
        {
            SceneSelectInitialVmCreatePhase(this, initialVmIndex);
        }
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_CAPTION);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_UNIT);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_100000);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_10000);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_1000);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_100);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_10);
        SceneSelectCreateVmAt(this, SCENE_DETAIL_ATTEMPTS_1);

        initialGroupVm =
            this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT].GetVm();
        if (g_ResultSaveData->IsSceneGroupUnlocked(
                this->groupCursor.GetCurrent()) != 0)
        {
            initialGroupVm->SetColor1Interpolation(
                60, ANM_INTERP_LINEAR, initialGroupVm->color1.color,
                g_SceneGroupColors[this->groupCursor.GetCurrent()]);
        }
        else
        {
            initialGroupVm->SetColor1Interpolation(
                60, ANM_INTERP_LINEAR, initialGroupVm->color1.color,
                g_SceneLockedInitialColor);
        }
        this->UpdateSelectedSceneDetails();
    }
    case SCENE_SELECT_STATE_ACTIVE:
        break;
    }

    if ((this->stateTimer.current < 30) != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if ((this->stateTimer.current == 30) != 0)
    {
        for (initialSelectionIndex = 0;
             initialSelectionIndex <
                 g_SceneGroupCounts[SceneSelectInitialSelectionGroupPhase(this)];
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
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER);
        if (this->groupCursor.GetCurrent() <= SCENE_EXTRA_GROUP)
        {
            SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_LEVEL_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + SCENE_SELECT_LARGE_LEVEL_ONE);
        }
        else
        {
            SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_SPECIAL_EDITION_LABEL);
            this->sceneAnm->SetSprite(
                SCENE_MENU_VM(this->vmIds[SCENE_SELECT_ANM_SCRIPT_LARGE_LEVEL_NUMBER]),
                this->groupCursor.GetCurrent() + (SCENE_SELECT_LARGE_LEVEL_ONE - (SCENE_EXTRA_GROUP + 1)));
        }

        g_SelectedScene =
            &g_SceneGroups[this->groupCursor.GetCurrent()]
                          [activeSceneCursor.GetCurrent()];
        this->selectedScoreEntryIndex = g_SelectedScene->scoreEntryIndex;

        for (previousGroupIndex = 0;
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
        for (newGroupIndex = 0;
             newGroupIndex < g_SceneGroupCounts[this->groupCursor.GetCurrent()];
             newGroupIndex++)
        {
            SceneSelectNewGroupSceneVmPhase(this, newGroupIndex, groupDirection);
        }

        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                 groupDirection <= 0 ? SCENE_SELECT_BEST_SHOT_SLIDE_OUT_RIGHT
                                                     : SCENE_SELECT_BEST_SHOT_SLIDE_OUT_LEFT);
        SceneSelectCreateVmAt(this, SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE);
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                 SCENE_SELECT_BEST_SHOT_RESET_TINT);
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE,
                                 groupDirection > 0 ? SCENE_SELECT_BEST_SHOT_SLIDE_IN_FROM_RIGHT
                                                    : SCENE_SELECT_BEST_SHOT_SLIDE_IN_FROM_LEFT);
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_MISSION_CARD, SCENE_SELECT_ANM_HIDE_STALE_ASSET);
        this->stateTimer.Set(20);
        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_LEVEL_NUMBER]),
            (this->groupCursor.GetCurrent() >= SCENE_EXTRA_GROUP + 1
                 ? this->groupCursor.GetCurrent() - (SCENE_EXTRA_GROUP + 1)
                 : this->groupCursor.GetCurrent()) +
                SCENE_DETAIL_ORANGE_ONE);
        this->sceneAnm->SetSprite(
            SCENE_MENU_VM(this->vmIds[SCENE_DETAIL_SCENE_NUMBER]),
            activeSceneCursor.GetCurrent() + SCENE_DETAIL_ORANGE_ONE);
        this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
        this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_SCENE_DASH, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
        this->vmIds.SetInterrupt(SCENE_DETAIL_SCENE_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
        this->UpdateSelectedSceneDetails();
        g_ResultSaveData->profile.lastSelectedGroup =
            (i16)this->groupCursor.GetCurrent();
        g_ResultSaveData->profile.lastSelectedScene =
            (i16)activeSceneCursor.GetCurrent();

        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_PREVIOUS_LEVEL_ARROW, this->groupCursor.GetCurrent() != 0);
        SET_SCENE_VM_VISIBILITY(
            this, SCENE_SELECT_ANM_SCRIPT_NEXT_LEVEL_ARROW,
            this->groupCursor.GetCurrent() != this->groupCursor.GetCount() - 1);

        transitionGroupVm =
            this->vmIds.values[TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT].GetVm();
        if (g_ResultSaveData->IsSceneGroupUnlocked(
                this->groupCursor.GetCurrent()) != 0)
        {
            transitionGroupVm->SetColor1Interpolation(
                60, ANM_INTERP_LINEAR, transitionGroupVm->color1.color,
                g_SceneGroupColors[this->groupCursor.GetCurrent()]);
        }
        else
        {
            transitionGroupVm->SetColor1Interpolation(
                60, ANM_INTERP_LINEAR, transitionGroupVm->color1.color,
                g_SceneGroupColors[SCENE_GROUP_COUNT - 1]);
        }
    }
    else
    {
        if (g_ResultSaveData->IsSceneGroupUnlocked(
                SceneSelectPostTransitionGroupPhase(this)) != 0)
        {
            activeSceneCursor.SaveCurrent();
            if ((u16)(SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_UP) != 0 ||
                      (g_ControllerInputSlots[0].repeat & ScenePreviousInputMask()) != 0) != 0)
            {
                activeSceneCursor.Move(-1);
            }
            if ((u16)(SceneInputAnd(g_ControllerInputSlots[0].pressed, TH_BUTTON_DOWN) != 0 ||
                      (g_ControllerInputSlots[0].repeat & SceneNextInputMask()) != 0) != 0)
            {
                activeSceneCursor.Move(1);
            }

            if (activeSceneCursor.HasChanged())
            {
                g_SelectedScene =
                    &g_SceneGroups[this->groupCursor.GetCurrent()]
                                  [activeSceneCursor.GetCurrent()];
                this->selectedScoreEntryIndex =
                    g_SelectedScene->scoreEntryIndex;
                for (selectionIndex = 0;
                     selectionIndex <
                         g_SceneGroupCounts[this->groupCursor.GetCurrent()];
                     selectionIndex++)
                {
                    if (activeSceneCursor.GetCurrent() == selectionIndex)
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
                    activeSceneCursor.GetCurrent() + SCENE_DETAIL_ORANGE_ONE);
                this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
                this->vmIds.SetInterrupt(SCENE_DETAIL_LEVEL_SCENE_DASH, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
                this->vmIds.SetInterrupt(SCENE_DETAIL_SCENE_NUMBER, SCENE_DETAIL_REVEAL_SELECTION_NUMBER);
                this->UpdateSelectedSceneDetails();
                g_ResultSaveData->profile.lastSelectedScene =
                    (i16)activeSceneCursor.GetCurrent();
                goto update_preview_text;
            }

            if (SceneInputAnd(g_ControllerInputSlots[0].pressed, (u16)TH_BUTTON_MENU_CONFIRM) != 0)
            {
                g_SoundPlayer.PlaySoundByIdx(SOUND_SELECT, 0);
                g_SelectedScene =
                    &g_SceneGroups[this->groupCursor.GetCurrent()]
                                  [activeSceneCursor.GetCurrent()];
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
                selected = activeSceneCursor.GetCurrent();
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
                for (gameExitVmIndex = 0; gameExitVmIndex < SCENE_DETAIL_CAPTURE_STRIP_COUNT;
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
                SceneSelectClearPreviewVmPhase(this);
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
            SceneSelectCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT);
            SceneSelectCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT);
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
            for (menuExitSceneIndex = 0; menuExitSceneIndex < SCENE_ROW_COUNT;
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
            for (menuExitVmIndex = 0; menuExitVmIndex < SCENE_DETAIL_CAPTURE_STRIP_COUNT;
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
            SceneSelectClearPreviewVmPhase(this);
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }
    }
update_preview_text:
    if (SceneQueueSize(&this->selectionQueue) != 0 ||
        SceneQueueSize(&this->loadedSceneQueue) != 0)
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
            previewVm =
                SCENE_MENU_VM(this->vmIds.values[SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_IMAGE]);
            if (g_ResultSaveData->bestShotRecords[
                    this->selectedScoreEntryIndex].componentsLoaded != 0)
            {
                previewVm->loadedSprite->uvEnd.x =
                    (f32)g_ResultSaveData->bestShotRecords[
                        this->selectedScoreEntryIndex].width /
                    256.0f;
                previewVm->loadedSprite->uvEnd.y =
                    (f32)g_ResultSaveData->bestShotRecords[
                        this->selectedScoreEntryIndex].height /
                    256.0f;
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
#undef pendingSecondaryFree
#undef activeSceneCursor
#undef pendingPrimaryFree
#undef previewVm
#undef menuExitVmIndex
#undef menuExitSceneIndex
#undef gameExitVmIndex
#undef selected
#undef selectionIndex
#undef transitionGroupVm
#undef newGroupIndex
#undef previousGroupIndex
#undef initialSelectionIndex
#undef initialGroupVm
#undef initialVmIndex
#undef initialSceneIndex
#undef initialCursorIndex
#undef groupDirection
#undef i
#undef loadedGroupSize0
#undef loadedGroupFrontQueue
#undef loadedGroupFrontValue
#undef loadedGroupSize1
#undef groupPreviewSizePositiveQueue
#undef groupPreviewSizePositiveValue
#undef groupPreviewDataPositiveQueue
#undef groupPreviewDataPositiveValue
#undef scenePreviewSizePositiveQueue
#undef scenePreviewSizePositiveValue
#undef scenePreviewDataPositiveQueue
#undef scenePreviewDataPositiveValue
#undef groupPreviewDataPositiveFreeQueue
#undef groupPreviewDataPositiveFreeValue
#undef scenePreviewDataPositiveFreeQueue
#undef scenePreviewDataPositiveFreeValue
#undef loadedGroupNegativeSize
#undef groupPreviewSizeNegativeQueue
#undef groupPreviewSizeNegativeValue
#undef groupPreviewDataNegativeQueue
#undef groupPreviewDataNegativeValue
#undef groupPreviewDataNegativeFreeQueue
#undef groupPreviewDataNegativeFreeValue
}

#undef SET_SCENE_VM_VISIBILITY
#undef SCENE_MENU_VM

} // namespace th095
