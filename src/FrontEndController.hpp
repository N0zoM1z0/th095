#pragma once

#include "AnmVmId.hpp"
#include "Chain.hpp"
#include "ControllerButtonMapping.hpp"
#include "FrontEndGlobals.hpp"
#include "FrontEndPendingTextureData.hpp"
#include "ReplaySlots.hpp"
#include "ResultScreenReplayCursor.hpp"
#include "SceneData.hpp"
#include "SceneMenuVmIds.hpp"
#include "ScenePreviewDataQueue.hpp"
#include "SceneValueQueue.hpp"
#include "FrontEndTimer.hpp"

namespace th095
{

enum
{
    // Preview text for scenes outside the regular groups.
    SCENE_SPECIAL_ENTRY_COUNT = 10,
    SCENE_PREVIEW_COLUMN_COUNT = 3,
    MUSIC_ROOM_TRACK_CAPACITY = 32,
    MUSIC_ROOM_DESCRIPTION_LINES = 8,
    MUSIC_ROOM_LINE_SIZE = 64,
};

struct AnmLoaded;
struct ReplayManager;

enum FrontEndEntryMode
{
    FRONT_END_ENTRY_MAIN_MENU = 0,
    FRONT_END_ENTRY_SCENE_SELECT = 1,
    FRONT_END_ENTRY_REPLAY_BROWSER = 2,
};

// The selection queue packs a scene as (group << 8) | scene.
enum
{
    SCENE_SELECTION_GROUP_SHIFT = 8,
    SCENE_SELECTION_SCENE_MASK = 0xff,
};

struct FrontEndController
{
    AnmLoaded *sceneAnm;
    AnmLoaded *versionBadgeAnm;
    ZunTimer stateTimer;
    ZunTimer animationTimer;
    ResultScreenReplayCursor groupCursor;
    ResultScreenReplayCursor secondaryCursor;
    ResultScreenReplayCursor sceneCursors[SCENE_GROUP_COUNT];
    i32 selectedScoreEntryIndex;
    SceneAnmVmIdArray vmIds;
    u8 *ownedMissionMessageData;
    SceneEncodedText specialEncodedText[SCENE_SPECIAL_ENTRY_COUNT];
    i8 specialFaceAssetIndices[SCENE_SPECIAL_ENTRY_COUNT];
    i8 lastQueuedFaceAssetIndex;
    u8 unknown0e93;
    AnmVmIdStorage previewTextVmIds[SCENE_PREVIEW_COLUMN_COUNT];
    i32 previewTimer;
    u8 optionsSavedWindowed;
    u8 unknown0ea5[3];
    ReplayManager *replays[REPLAY_BROWSER_SLOT_COUNT];
    ControllerButtonMapping optionsButtonMapping;
    u8 unknown0ffa[2];
    char *musicCommentFile;
    char musicTrackTitles[MUSIC_ROOM_TRACK_CAPACITY][MUSIC_ROOM_LINE_SIZE];
    char musicTrackPaths[MUSIC_ROOM_TRACK_CAPACITY][MUSIC_ROOM_LINE_SIZE];
    char musicTrackDescriptions[MUSIC_ROOM_TRACK_CAPACITY]
                                [MUSIC_ROOM_DESCRIPTION_LINES][MUSIC_ROOM_LINE_SIZE];
    struct MusicRoomVmIds
    {
        AnmVmIdStorage tracks[MUSIC_ROOM_TRACK_CAPACITY];
        AnmVmIdStorage descriptions[MUSIC_ROOM_DESCRIPTION_LINES];
    } musicVms;
    u8 unknown60a0[0x60];
    AnmVmIdStorage versionBadgeVm;
    i32 musicTrackCount;
    i32 transitionReady;
    i32 state;
    FrontEndRequestedState requestedState;
    u8 unknown6114[0x0c];
    FrontEndControllerFlagBits flagBits;
    FrontEndEntryMode entryMode;
    SceneValueQueue selectionQueue;
    SceneValueQueue loadedSceneQueue;
    ScenePreviewDataQueue groupPreviewDataQueue;
    SceneValueQueue groupPreviewSizeQueue;
    ScenePreviewDataQueue scenePreviewDataQueue;
    SceneValueQueue scenePreviewSizeQueue;
    SceneValueQueue groupPreviewQueue;
    SceneValueQueue scenePreviewQueue;
    SceneValueQueue loadedGroupQueue;
    SceneFaceAssetQueue faceAssetQueue;
    u8 unknown63c0[0x0c];
    FrontEndPendingTextureData pendingTextures;
    ChainElem *calcChain;
    ChainElem *drawChain;
    char helpAnmPath[260]; // Win32 MAX_PATH
    i32 helpAnmSize;
    u8 *helpAnmData;

    FrontEndController();
    ~FrontEndController();
    ZunResult Initialize();
    static void __fastcall LoadResources(void *unused);
    static void __fastcall LoadThread(void *unused);
    static FrontEndController *__fastcall Create(FrontEndEntryMode entryMode);
    void Destroy();
    ChainCallbackResult Update();
    ChainCallbackResult UpdateMainMenu();
    i32 UpdateHelpMenu();
    i32 UpdateMusicRoom();
    ChainCallbackResult UpdateReplayBrowser();
    ChainCallbackResult UpdateOptionsMenu();
    ChainCallbackResult UpdateSceneSelect();
    ZunResult LoadReplaySlot(i32 slot, char *path);
    void RefreshSceneSelection(i32 selectedScoreEntryIndex);
    void BuildScenePreviewText();
    void UpdateSelectedSceneDetails();
    void CloseMainMenu();
    void UpdateMainMenuSelection();
    void SetDetailDigitSprite(i32 vmIndex, i32 spriteIndex);
    void ShowDetailDigit(i32 vmIndex);
    void HideDetailDigit(i32 vmIndex);
    i32 GetSelectedGroup()
    {
        return this->groupCursor.current;
    }
    char *ResolveSceneText(SceneEncodedText encodedText, i32 column, i32 group, i32 scene);
    static ChainCallbackResult __fastcall OnUpdate(void *controller);
    ChainCallbackResult Draw();
    static ChainCallbackResult __fastcall OnDraw(void *controller);

private:
    inline void SetDetailDigitSpriteInline(i32 vmIndex, i32 spriteIndex);
    inline void ShowDetailDigitInline(i32 vmIndex);
    inline void HideDetailDigitInline(i32 vmIndex);
    __forceinline void SetOptionDigitSprite(i32 vmIndex, i32 digit);
    __forceinline void UpdateAimButtonSprites();
    __forceinline void UpdatePhotoButtonSprites();
    __forceinline void UpdateMenuButtonSprites();
    __forceinline void UpdateBgmVolumeSprites(i32 value);
    __forceinline void UpdateSfxVolumeSprites(i32 value);
    __forceinline void UpdateWindowModeSprites();
    __forceinline void UpdateOptionsSelectionSprites();
};


typedef char FrontEndLifecyclePendingTextureDataLayout[
    (sizeof(FrontEndPendingTextureData) == 0x34 &&
     offsetof(FrontEndController, pendingTextures) == 0x63cc &&
     offsetof(FrontEndPendingTextureData, primaryData) == 0x04 &&
     offsetof(FrontEndPendingTextureData, primarySize) == 0x10 &&
     offsetof(FrontEndPendingTextureData, secondaryData) == 0x1c &&
     offsetof(FrontEndPendingTextureData, secondarySize) == 0x28) ? 1 : -1];
typedef char FrontEndMenuVmLayout[
    (offsetof(FrontEndController, vmIds) == 0xbf4 &&
     offsetof(FrontEndController, vmIds) + sizeof(SceneAnmVmIdArray) ==
         offsetof(FrontEndController, ownedMissionMessageData) &&
     offsetof(FrontEndController, previewTextVmIds) == 0xe94 &&
     offsetof(FrontEndController, versionBadgeVm) == 0x6100) ? 1 : -1];
typedef char FrontEndLifecycleOwnedMissionDataAtE5C[
    (offsetof(FrontEndController, ownedMissionMessageData) == 0xe5c)
        ? 1
        : -1];
typedef char FrontEndLifecycleSpecialEncodedTextAtE60[
    (offsetof(FrontEndController, specialEncodedText) == 0xe60) ? 1 : -1];
typedef char FrontEndLifecycleDisplayStateAtE92[
    (offsetof(FrontEndController, lastQueuedFaceAssetIndex) == 0xe92) ? 1
                                                                   : -1];
typedef char FrontEndControllerSceneDisplayAtE88[
    (offsetof(FrontEndController, specialEncodedText) == 0xe60 &&
     offsetof(FrontEndController, specialFaceAssetIndices) == 0xe88 &&
     offsetof(FrontEndController, previewTimer) == 0xea0) ? 1 : -1];
typedef char FrontEndLifecycleReplaysAtEA8[
    (offsetof(FrontEndController, replays) == 0xea8) ? 1 : -1];
typedef char FrontEndControllerOptionsLayout[
    (offsetof(FrontEndController, optionsSavedWindowed) == 0xea4 &&
     offsetof(FrontEndController, optionsButtonMapping) == 0xfe8) ? 1 : -1];
typedef char FrontEndControllerMusicRoomLayout[
    (offsetof(FrontEndController, musicCommentFile) == 0xffc &&
     offsetof(FrontEndController, musicTrackTitles) == 0x1000 &&
     offsetof(FrontEndController, musicTrackPaths) == 0x1800 &&
     offsetof(FrontEndController, musicTrackDescriptions) == 0x2000 &&
     offsetof(FrontEndController, musicVms) == 0x6000 &&
     offsetof(FrontEndController::MusicRoomVmIds, descriptions) == 0x80 &&
     sizeof(FrontEndController::MusicRoomVmIds) == 0xa0 &&
     offsetof(FrontEndController, musicTrackCount) == 0x6104) ? 1 : -1];
typedef char FrontEndControllerSceneQueues[
    (offsetof(FrontEndController, selectionQueue) == 0x6128 &&
     offsetof(FrontEndController, loadedSceneQueue) == 0x6170 &&
     offsetof(FrontEndController, groupPreviewDataQueue) == 0x61b8 &&
     offsetof(FrontEndController, groupPreviewSizeQueue) == 0x6200 &&
     offsetof(FrontEndController, scenePreviewDataQueue) == 0x6248 &&
     offsetof(FrontEndController, scenePreviewSizeQueue) == 0x6290 &&
     offsetof(FrontEndController, groupPreviewQueue) == 0x62d8 &&
     offsetof(FrontEndController, scenePreviewQueue) == 0x6320 &&
     offsetof(FrontEndController, loadedGroupQueue) == 0x6368) ? 1 : -1];
typedef char FrontEndControllerSelectedScoreAtBF0[
    (offsetof(FrontEndController, selectedScoreEntryIndex) == 0xbf0) ? 1 : -1];
typedef char FrontEndControllerUpdateFields[
    (offsetof(FrontEndController, versionBadgeAnm) == 0x04 &&
     offsetof(FrontEndController, stateTimer) == 0x08 &&
     offsetof(FrontEndController, animationTimer) == 0x14 &&
     offsetof(FrontEndController, groupCursor) == 0x20 &&
     offsetof(FrontEndController, secondaryCursor) == 0xf8 &&
     offsetof(FrontEndController, transitionReady) == 0x6108 &&
     offsetof(FrontEndController, state) == 0x610c) ? 1 : -1];
typedef char FrontEndControllerRequestedStateAt6110[
    (offsetof(FrontEndController, requestedState) == 0x6110) ? 1 : -1];
typedef char FrontEndLifecycleFlagsAt6120[
    (offsetof(FrontEndController, flagBits) == 0x6120) ? 1 : -1];
typedef char FrontEndLifecycleEntryModeAt6124[
    (offsetof(FrontEndController, entryMode) == 0x6124) ? 1 : -1];
typedef char FrontEndLifecyclePendingPrimaryAt63D0[
    (offsetof(FrontEndController, pendingTextures) +
         offsetof(FrontEndPendingTextureData, primaryData) == 0x63d0)
        ? 1
        : -1];
typedef char FrontEndLifecyclePendingSecondaryAt63E8[
    (offsetof(FrontEndController, pendingTextures) +
         offsetof(FrontEndPendingTextureData, secondaryData) == 0x63e8)
        ? 1
        : -1];
typedef char FrontEndControllerStateHistoryAt63B0[
    (offsetof(FrontEndController, faceAssetQueue) == 0x63b0 &&
     offsetof(SceneFaceAssetQueue, count) == 0x0c) ? 1 : -1];
typedef char FrontEndLifecycleChainsAt6400[
    (offsetof(FrontEndController, calcChain) == 0x6400 &&
     offsetof(FrontEndController, drawChain) == 0x6404)
        ? 1
        : -1];
typedef char FrontEndControllerHelpPageLayout[
    (offsetof(FrontEndController, helpAnmPath) == 0x6408 &&
     offsetof(FrontEndController, helpAnmSize) == 0x650c &&
     offsetof(FrontEndController, helpAnmData) == 0x6510) ? 1 : -1];
typedef char FrontEndLifecycleSizeIs6514[
    (sizeof(FrontEndController) == 0x6514) ? 1 : -1];

} // namespace th095
