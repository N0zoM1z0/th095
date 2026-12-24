#include "Global.hpp"
#include "FileOpenSource.hpp"
#include "FrontEndController.hpp"
#include "Main.hpp"
#include "ScoreData.hpp"
#include "SupervisorLockSlot.hpp"

#include <stdio.h>

enum
{
    // mission%.3d.anm numbers the scene preview this far above the group one.
    SCENE_PREVIEW_ARCHIVE_INDEX_OFFSET = 100,
};

namespace th095
{




// Queued in place of a score entry when a finished load has no preview.
enum { SCENE_LOAD_NO_PREVIEW = -1 };

static __forceinline i32 AssetQueueFront(SceneValueQueue *queue)
{
    if (ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
    {
        AcquireSceneQueuePayload();
        return ReadSceneQueueWord32(queue->words[0].value);
    }
    return 0;
}

static __forceinline i32 AssetQueueSize(SceneValueQueue *queue)
{
    return ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value);
}

static __forceinline i32 AssetQueueSize(ScenePreviewDataQueue *queue)
{
    return static_cast<i32>(ReadSceneQueueAddressWord(queue->words[SCENE_QUEUE_COUNT_WORD].bits));
}

static __forceinline void AssetQueueRead(SceneValueQueue *queue, i32 *value)
{
    if (ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value) > 0)
    {
        AcquireSceneQueuePayload();
        *value = ReadSceneQueueWord32(queue->words[0].value);
    }
    else
    {
        *value = 0;
    }
}

static __forceinline void AssetQueuePush(SceneValueQueue *queue, i32 value)
{
    if (ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value) < ReadSceneQueueWord32(queue->words[SCENE_QUEUE_CAPACITY_WORD].value))
    {
        WriteSceneQueueWord32(queue->words[ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value)].value, value);
        IncrementSceneQueueCount32(queue->words[SCENE_QUEUE_COUNT_WORD].value);
    }
}

static __forceinline void AssetQueuePushPointer(ScenePreviewDataQueue *queue,
                                                u8 **value)
{
#include "ScenePreviewDataPublish.inl"
}

static __forceinline void AssetQueuePushNull(ScenePreviewDataQueue *queue)
{
#include "ScenePreviewDataPublishNull.inl"
}

static __forceinline void AssetQueuePushValue(SceneValueQueue *queue,
                                              i32 *value)
{
    if (ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value) < ReadSceneQueueWord32(queue->words[SCENE_QUEUE_CAPACITY_WORD].value))
    {
        WriteSceneQueueWord32(queue->words[ReadSceneQueueWord32(queue->words[SCENE_QUEUE_COUNT_WORD].value)].value, *value);
        IncrementSceneQueueCount32(queue->words[SCENE_QUEUE_COUNT_WORD].value);
    }
}

static __forceinline u32 SceneSelectionAssetsSupervisorStopRequested()
{
    return g_Supervisor.flags.receivedCloseMsg;
}

static __forceinline i32 SceneSelectionAssetsExitRequested()
{
    // Nonzero is also a stop request, not proof that asset loading completed.
    i32 value;
    ReadWorkerSignal(value, g_Supervisor.replayScanWorker.exitSignal);
    return value;
}

void __fastcall LoadSceneSelectionAssets(void *threadParameter)
{
    i32 overlaySize;
    u8 *overlayImage;
    char path[0x100];
    i32 frontSize;
    u8 *primaryData;
    i32 slot;
    char facePath[256];
    FrontEndController *view;
    i32 queueValue;
    view = g_ActiveMenuController;

    while (true)
    {
        if (SceneSelectionAssetsSupervisorStopRequested() != 0)
        {
            break;
        }
        if (view->flagBits.assetLoadStopRequested != 0)
        {
            break;
        }
        if (SceneSelectionAssetsExitRequested() != 0)
        {
            break;
        }

        g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
        if (AssetQueueSize(&view->selectionQueue) == 0 &&
            AssetQueueSize(&view->groupPreviewQueue) == 0 &&
            view->faceAssetQueue.count == 0)
        {
            g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
            Sleep(1);
            continue;
        }
        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;

        /* Face/status pages take priority over mission thumbnails. */
        if (view->faceAssetQueue.count > 0)
        {
            queueValue = view->faceAssetQueue.indices[0];
            sprintf(facePath, "fc%.2d.anm", queueValue);
            view->pendingTextures.primaryData
                [view->pendingTextures.count] = FileSystem::OpenFile(
                    facePath,
                    &view
                         ->pendingTextures.primarySize
                              [view->pendingTextures.count],
                    FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
            if (view
                    ->pendingTextures.primaryData
                         [view->pendingTextures.count] != 0)
            {
                sprintf(facePath, "fc%.2db.anm", queueValue);
                view
                    ->pendingTextures.secondaryData
                         [view->pendingTextures.count] = FileSystem::OpenFile(
                        facePath,
                        &view->pendingTextures.secondarySize
                             [view->pendingTextures.count],
                        FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
                g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
                view->pendingTextures.count++;
                g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
            }

            g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
            for (slot = 0; slot < 2; slot++)
            {
                view->faceAssetQueue.indices[slot] =
                    view->faceAssetQueue.indices[slot + 1];
            }
            view->faceAssetQueue.count--;
            view->faceAssetQueue.indices[2] = 0;
            g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
        }
        else
        {
            if (AssetQueueSize(&view->selectionQueue) != 0)
            {
                AssetQueueRead(&view->selectionQueue,
                               &queueValue);

                if (g_ResultSaveData->LoadBestShotForScene(
                        queueValue >> SCENE_SELECTION_GROUP_SHIFT,
                        queueValue & SCENE_SELECTION_SCENE_MASK) == ZUN_SUCCESS)
                {
                    while (AssetQueueSize(&view->loadedSceneQueue) != 0)
                    {
                        Sleep(SCENE_ASSET_POLL_MILLISECONDS);
#include "SceneSelectionAssetWaitCancellation.inl"
                    }

                    g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
                    AssetQueuePush(
                        &view->loadedSceneQueue,
                        g_SceneGroups[queueValue >> SCENE_SELECTION_GROUP_SHIFT]
                                     [queueValue & SCENE_SELECTION_SCENE_MASK]
                            .scoreEntryIndex);
                    g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
                }
                else
                {
                    while (AssetQueueSize(&view->loadedSceneQueue) != 0)
                    {
                        Sleep(SCENE_ASSET_POLL_MILLISECONDS);
#include "SceneSelectionAssetWaitCancellation.inl"
                    }

                    g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
                    AssetQueuePush(&view->loadedSceneQueue, SCENE_LOAD_NO_PREVIEW);
                    g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
                }
                g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
                view->selectionQueue.Pop();
                g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
            }
            else if (view->groupPreviewQueue.Size() != 0)
            {
                AssetQueueRead(&view->groupPreviewQueue,
                               &queueValue);
                if (queueValue >= 0)
                {
                    sprintf(path, "mission%.3d.anm",
                            queueValue);
                    primaryData = FileSystem::OpenFile(
                        path, &frontSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
                    if (primaryData != NULL)
                    {
                        sprintf(path, "mission%.3d.anm",
                                AssetQueueFront(
                                    &view->scenePreviewQueue) +
                                    SCENE_PREVIEW_ARCHIVE_INDEX_OFFSET);
                        overlayImage = FileSystem::OpenFile(
                            path, &overlaySize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
#include "ScenePreviewDataWait.inl"

                        g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
                        AssetQueuePushPointer(
                            &view->groupPreviewDataQueue,
                            &primaryData);
                        AssetQueuePush(&view->groupPreviewSizeQueue,
                                       frontSize);
                        AssetQueuePushPointer(
                            &view->scenePreviewDataQueue,
                            &overlayImage);
                        AssetQueuePush(&view->scenePreviewSizeQueue,
                                       overlaySize);
                        AssetQueuePushValue(&view->loadedGroupQueue,
                                            &queueValue);
                        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
                    }
                }
                else
                {
                    sprintf(path, "mission_%.2d.anm",
                            -queueValue);
                    primaryData = FileSystem::OpenFile(
                        path, &frontSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
                    if (primaryData != NULL)
                    {
#include "ScenePreviewDataWait.inl"

                        g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
                        AssetQueuePushPointer(
                            &view->groupPreviewDataQueue,
                            &primaryData);
                        AssetQueuePush(&view->groupPreviewSizeQueue,
                                       frontSize);
                        AssetQueuePushNull(&view->scenePreviewDataQueue);
                        AssetQueuePush(&view->scenePreviewSizeQueue, 0);
                        AssetQueuePushValue(&view->loadedGroupQueue,
                                            &queueValue);
                        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
                    }
                }

                g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
                view->groupPreviewQueue.Pop();
                view->scenePreviewQueue.Pop();
                g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
                g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
            }
        }
    }

    WriteWorkerSignal(g_Supervisor.replayScanWorker.active, 0);
    WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal, 1);
}

} // namespace th095
