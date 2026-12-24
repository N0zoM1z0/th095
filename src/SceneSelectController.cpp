#include "SceneSelect.hpp"
#include "AnmDrawLayer.hpp"
#include "SceneSelectAnm.hpp"
#include "AnmManager.hpp"
#include "FrontEndController.hpp"
#include "TextAnmScript.hpp"
#include "SupervisorLockSlot.hpp"

namespace th095
{

// Target 0x004CA308 is the scene-text decoder's zero-initialized 0x40-byte
// scratch buffer.
DIFFABLE_STATIC_ARRAY(u8, 0x40, g_SceneTextBuffer);

// Retail passes the decoded string as the DrawTextLeft format argument. The
// call sites have the same five stack arguments through this literal-text
// wrapper, which keeps decoded text out of the format position in normal play.
void __cdecl SceneWriteText(AnmManager *manager,
                           AnmVm *vm, u32 color, u32 shadowColor,
                           const char *text)
{
    manager->DrawTextLeft(vm, color, shadowColor, "%s", text);
}

#define DRAW_SCENE_PREVIEW_TEXT(vm, textColor, text) \
    SceneWriteText(g_AnmManager, vm, textColor, 0, text)

enum
{
    SCENE_PREVIEW_GLYPH_SIZE = 19,
    SCENE_PREVIEW_NOTE_COLOR = 0x00df8f8f,
    SCENE_PREVIEW_TITLE_COLOR = 0x00cfcfff,
    // The three lines are redrawn one after another once the cursor settles.
    SCENE_PREVIEW_FIRST_LINE_FRAME = 8,
    SCENE_PREVIEW_LINE_INTERVAL = 4,
    // Encoded titles are keyed by (group, scene); the fixed messages use this
    // group number and their message slot.
    SCENE_TEXT_MESSAGE_GROUP = 98,
    // Each encoded line is SCENE_TEXT_LINE_BYTES long and is decoded with a
    // running additive key.
    SCENE_TEXT_LINE_BYTES = 0x40,
    SCENE_TEXT_KEY_SCENE_FACTOR = 11,
    SCENE_TEXT_KEY_GROUP_FACTOR = 7,
    SCENE_TEXT_KEY_BASE = 58,
    SCENE_TEXT_KEY_COLUMN_STEP = 23,
};

enum ScenePreviewMessageSlot
{
    SCENE_PREVIEW_LOCKED = 0,
    SCENE_PREVIEW_UNATTEMPTED = 1,
    SCENE_PREVIEW_BELOW_REQUIREMENT = 2,
    SCENE_PREVIEW_ATTEMPTED = 3,
};

static __forceinline void RefreshSelectionQueuePush(
    SceneValueQueue *queue, i32 value)
{
    if (ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value) < ReadSceneQueueWord32(queue->words[SCENE_QUEUE_CAPACITY_WORD].value))
    {
        WriteSceneQueueWord32(queue->words[ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value)].value, value);
        IncrementSceneQueueCount32(queue->words[SCENE_QUEUE_COUNT_WORD].value);
    }
}

void FrontEndController::RefreshSceneSelection(i32)
{
    i8 faceIdx;
    i32 activeGroup;
    i32 cursorGroup;
    i32 refreshSelectedScene;
    SceneValueQueue *refreshSelectionQueue;
    i32 groupToLock;
    i32 groupToUnlock;
    i32 refreshStateGroup;

    g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;

    activeGroup = this->groupCursor.current;
    cursorGroup = this->groupCursor.current;
    refreshSelectedScene = this->sceneCursors[cursorGroup].current;
    refreshSelectionQueue = &this->selectionQueue;
    RefreshSelectionQueuePush(
        refreshSelectionQueue,
        (activeGroup << SCENE_SELECTION_GROUP_SHIFT) | refreshSelectedScene);

    this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_BEST_SHOT_COMMENT,
                             SCENE_SELECT_ANM_DISMISS_BEST_SHOT_COMMENT);

    groupToUnlock = this->groupCursor.current;
    if (g_ResultSaveData->IsSceneGroupUnlocked(groupToUnlock) != 0)
    {
        this->groupPreviewQueue.Push(
            g_SelectedScene->groupPreviewAssetSelector);
        this->scenePreviewQueue.Push(
            g_SelectedScene->scenePreviewAssetSelector);
    }
    else
    {
        groupToLock = this->groupCursor.current;
        this->groupPreviewQueue.Push(-(groupToLock + 1));
        this->scenePreviewQueue.Push(0);
    }

    faceIdx = 0;
    refreshStateGroup = this->groupCursor.current;
    if (g_ResultSaveData->IsSceneGroupUnlocked(refreshStateGroup) == 0)
    {
        faceIdx = this->specialFaceAssetIndices[SCENE_PREVIEW_LOCKED];
    }
    else if (g_ResultSaveData->scoreEntries[g_SelectedScene->scoreEntryIndex].score == 0)
    {
        if (g_ResultSaveData->scoreEntries[g_SelectedScene->scoreEntryIndex].captureTime == 0)
        {
            faceIdx = this->specialFaceAssetIndices[SCENE_PREVIEW_UNATTEMPTED];
        }
        else
        {
            faceIdx = this->specialFaceAssetIndices[SCENE_PREVIEW_ATTEMPTED];
        }
    }
    else if (g_ResultSaveData->scoreEntries[g_SelectedScene->scoreEntryIndex].score <
             g_SelectedScene->scoreRequirement)
    {
        faceIdx = this->specialFaceAssetIndices[SCENE_PREVIEW_BELOW_REQUIREMENT];
    }
    else
    {
        faceIdx = g_SelectedScene->faceAssetIndex;
    }

    if (faceIdx != this->lastQueuedFaceAssetIndex)
    {
        // Keep the first two requests; replace the newest if all three slots are occupied.
        if (this->faceAssetQueue.count >
            ARRAY_SIZE_SIGNED(this->faceAssetQueue.indices) - 1)
        {
            this->faceAssetQueue.count =
                ARRAY_SIZE_SIGNED(this->faceAssetQueue.indices) - 1;
        }
        this->faceAssetQueue.indices[this->faceAssetQueue.count] = faceIdx;
        this->faceAssetQueue.count++;
        this->lastQueuedFaceAssetIndex = faceIdx;
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT, SCENE_SELECT_ANM_HIDE_STALE_ASSET);
        this->vmIds.SetInterrupt(SCENE_SELECT_ANM_SCRIPT_PORTRAIT_LOWER, SCENE_SELECT_ANM_HIDE_STALE_ASSET);
    }

    g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
    this->previewTimer = 0;
}

#define PREVIEW_TEXT_VM(slot) \
    this->previewTextVmIds[slot]

// The three dynamic columns belong to text.anm, published by Supervisor.
#define BUILD_SCENE_PREVIEW_LINE(vmSlot, scriptIndex, columnIndex)                      \
    PREVIEW_TEXT_VM(vmSlot) =                                                           \
        g_Supervisor.textAnm->CreateVm(scriptIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);     \
    g_AnmManager->GetVm(PREVIEW_TEXT_VM(vmSlot))->glyphHeight = SCENE_PREVIEW_GLYPH_SIZE; \
    g_AnmManager->GetVm(PREVIEW_TEXT_VM(vmSlot))->glyphWidth = SCENE_PREVIEW_GLYPH_SIZE;  \
    if (g_ResultSaveData->IsSceneGroupUnlocked(this->GetSelectedGroup()) == 0)          \
    {                                                                                   \
        DRAW_SCENE_PREVIEW_TEXT(                                                        \
            g_AnmManager->GetVm(PREVIEW_TEXT_VM(vmSlot)), SCENE_PREVIEW_NOTE_COLOR,          \
            this->ResolveSceneText(                                                     \
                this->specialEncodedText[SCENE_PREVIEW_LOCKED],                         \
                columnIndex, SCENE_TEXT_MESSAGE_GROUP, SCENE_PREVIEW_LOCKED));                              \
    }                                                                                   \
    else if (g_ResultSaveData->scoreEntries[g_SelectedScene->scoreEntryIndex]           \
                 .score == 0)                                                           \
    {                                                                                   \
        if (g_ResultSaveData->scoreEntries[g_SelectedScene->scoreEntryIndex]            \
                .captureTime == 0)                                                      \
        {                                                                               \
            DRAW_SCENE_PREVIEW_TEXT(                                                    \
                g_AnmManager->GetVm(PREVIEW_TEXT_VM(vmSlot)), SCENE_PREVIEW_NOTE_COLOR,      \
                this->ResolveSceneText(                                                 \
                    this->specialEncodedText[SCENE_PREVIEW_UNATTEMPTED],                \
                    columnIndex, SCENE_TEXT_MESSAGE_GROUP, SCENE_PREVIEW_UNATTEMPTED));                     \
        }                                                                               \
        else                                                                            \
        {                                                                               \
            DRAW_SCENE_PREVIEW_TEXT(                                                    \
                g_AnmManager->GetVm(PREVIEW_TEXT_VM(vmSlot)), SCENE_PREVIEW_NOTE_COLOR,      \
                this->ResolveSceneText(                                                 \
                    this->specialEncodedText[SCENE_PREVIEW_ATTEMPTED],                  \
                    columnIndex, SCENE_TEXT_MESSAGE_GROUP, SCENE_PREVIEW_ATTEMPTED));                       \
        }                                                                               \
    }                                                                                   \
    else if (g_ResultSaveData->scoreEntries[g_SelectedScene->scoreEntryIndex]           \
                 .score < g_SelectedScene->scoreRequirement)                            \
    {                                                                                   \
        DRAW_SCENE_PREVIEW_TEXT(                                                        \
            g_AnmManager->GetVm(PREVIEW_TEXT_VM(vmSlot)), SCENE_PREVIEW_NOTE_COLOR,          \
            this->ResolveSceneText(                                                     \
                this->specialEncodedText[SCENE_PREVIEW_BELOW_REQUIREMENT],              \
                columnIndex, SCENE_TEXT_MESSAGE_GROUP, SCENE_PREVIEW_BELOW_REQUIREMENT));                   \
    }                                                                                   \
    else                                                                                \
    {                                                                                   \
        DRAW_SCENE_PREVIEW_TEXT(                                                        \
            g_AnmManager->GetVm(PREVIEW_TEXT_VM(vmSlot)), SCENE_PREVIEW_TITLE_COLOR,          \
            g_SelectedScene->encodedTitleText != 0                                      \
                ? this->ResolveSceneText(                                               \
                      g_SelectedScene->encodedTitleText, columnIndex,                   \
                      g_SelectedScene->group, g_SelectedScene->scene)                   \
                : " ");                                                                 \
    }

void FrontEndController::BuildScenePreviewText()
{
    if (this->previewTimer == 0)
    {
        g_AnmManager->SetInterrupt(PREVIEW_TEXT_VM(0), TEXT_ANM_SCENE_PREVIEW_FADE_OUT);
        g_AnmManager->SetInterrupt(PREVIEW_TEXT_VM(1), TEXT_ANM_SCENE_PREVIEW_FADE_OUT);
        g_AnmManager->SetInterrupt(PREVIEW_TEXT_VM(2), TEXT_ANM_SCENE_PREVIEW_FADE_OUT);
    }
    else if (this->previewTimer == SCENE_PREVIEW_FIRST_LINE_FRAME)
    {
        BUILD_SCENE_PREVIEW_LINE(0, TEXT_ANM_SCRIPT_SCENE_PREVIEW_TOP, 0);
    }
    else if (this->previewTimer ==
             SCENE_PREVIEW_FIRST_LINE_FRAME + SCENE_PREVIEW_LINE_INTERVAL)
    {
        BUILD_SCENE_PREVIEW_LINE(1, TEXT_ANM_SCRIPT_SCENE_PREVIEW_MIDDLE, 1);
    }
    else if (this->previewTimer ==
             SCENE_PREVIEW_FIRST_LINE_FRAME + SCENE_PREVIEW_LINE_INTERVAL * 2)
    {
        BUILD_SCENE_PREVIEW_LINE(2, TEXT_ANM_SCRIPT_SCENE_PREVIEW_BOTTOM, 2);
    }

    this->previewTimer++;
}

#undef BUILD_SCENE_PREVIEW_LINE
#undef PREVIEW_TEXT_VM
#undef DRAW_SCENE_PREVIEW_TEXT

char *FrontEndController::ResolveSceneText(
    SceneEncodedText encodedText,
    i32 column, i32 argument1, i32 argument2)
{
    const u8 *source;
    {
        u8 key;
        source = encodedText + column * SCENE_TEXT_LINE_BYTES;
        key = argument2 * SCENE_TEXT_KEY_SCENE_FACTOR +
              argument1 * SCENE_TEXT_KEY_GROUP_FACTOR + SCENE_TEXT_KEY_BASE;
        for (i32 index = 0; index < SCENE_TEXT_LINE_BYTES; index++, source++)
        {
            g_SceneTextBuffer[index] = *source + key;
            key += (column + 1) * SCENE_TEXT_KEY_COLUMN_STEP + index;
        }
    }
    return (char *)g_SceneTextBuffer;
}

} // namespace th095
