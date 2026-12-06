#pragma once

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

typedef const u8 *SceneEncodedText;

enum
{
    SCENE_GROUP_COUNT = 12,
    SCENE_EXTRA_GROUP = 10,
};

// The catalog borrows read-only resource names. mission.msg populates the
// separate score, title and face fields.
struct SceneDefinition
{
    i32 scoreEntryIndex;
    i32 group;
    i32 scene;
    const char *stageDataPath;
    const char *enemyAnmPath;
    const char *enemyEclPath;
    const char *musicPath;
    i32 frontScriptIndex;
    i8 groupPreviewAssetSelector;
    i8 scenePreviewAssetSelector;
    u8 unknown022[2];
    i32 scoreRequirement;
    SceneEncodedText encodedTitleText; // Borrows the controller's mission data.
    i8 faceAssetIndex;
    u8 unknown02d[3];
};

typedef char SceneDefinitionSizeIs30[
    (sizeof(SceneDefinition) == 0x30) ? 1 : -1];
typedef char SceneDefinitionGroupAndSceneAt04[
    (offsetof(SceneDefinition, group) == 0x04 &&
     offsetof(SceneDefinition, scene) == 0x08) ? 1 : -1];
typedef char SceneDefinitionPathsAt0C[
    (offsetof(SceneDefinition, stageDataPath) == 0x0c &&
     offsetof(SceneDefinition, enemyAnmPath) == 0x10 &&
     offsetof(SceneDefinition, enemyEclPath) == 0x14 &&
     offsetof(SceneDefinition, musicPath) == 0x18) ? 1 : -1];
typedef char SceneDefinitionPreviewSelectorsAt20[
    (offsetof(SceneDefinition, groupPreviewAssetSelector) == 0x20 &&
     offsetof(SceneDefinition, scenePreviewAssetSelector) == 0x21) ? 1 : -1];
typedef char SceneDefinitionMissionFieldsAt24[
    (offsetof(SceneDefinition, scoreRequirement) == 0x24 &&
     offsetof(SceneDefinition, encodedTitleText) == 0x28 &&
     offsetof(SceneDefinition, faceAssetIndex) == 0x2c) ? 1 : -1];

extern SceneDefinition *g_SceneGroups[SCENE_GROUP_COUNT];
extern i32 g_SceneGroupCounts[SCENE_GROUP_COUNT];
extern i32 g_SceneUnlockScoreRequirements[SCENE_GROUP_COUNT];
extern i32 g_SceneUnlockCaptureRequirements[SCENE_GROUP_COUNT];
extern i32 g_SceneUnlockGroupCaptureRequirements[SCENE_GROUP_COUNT];
extern SceneDefinition *g_SelectedScene;

} // namespace th095
