#ifndef TH095_SCORE_DATA_HPP
#define TH095_SCORE_DATA_HPP

#include "Global.hpp"
#include "Rng.hpp"
#include "ScoreRecords.hpp"
#include <string.h>
#include <time.h>

namespace th095
{

typedef u8 ResultBestShotPayloadFormat;
enum ResultBestShotPayloadFormatValue
{
    RESULT_BEST_SHOT_PAYLOAD_COMPRESSED_PIXELS = 1,
    RESULT_BEST_SHOT_PAYLOAD_COMMENT_AND_COMPRESSED_PIXELS = 2,
};

enum
{
    RESULT_BEST_SHOT_FILE_MAGIC = 0x53545342, // "BSTS" on disk
    RESULT_BEST_SHOT_WRITER_GAME_VERSION_102A = 0x102
};

// photoIndex of a best shot taken without using a numbered photo.
enum { RESULT_BEST_SHOT_NO_PHOTO_INDEX = -1 };

static const i32 RESULT_BEST_SHOT_A4R4G4B4_BYTES = 2;
static const i32 RESULT_BEST_SHOT_BGR24_BYTES = 3;

// The file prefix ends before comment; the optional comment ends before valid.
// The tail is runtime-only and owns the file and decoded pixel buffers.
struct ResultBestShotRecord
{
    u32 magic;
    ResultBestShotPayloadFormat payloadFormat;
    u8 bytesPerPixel; // Packed pixel stride, not the number of color channels.
    u16 group;
    u16 scene;
    u16 writerGameVersion;
    u16 width;
    u16 height;
    i32 score;
    f32 slowRate;
    char comment[PHOTO_COMMENT_SIZE];
    u8 valid;
    u8 componentsLoaded;
    u8 unknown06a[2];
    i32 photoIndex;
    u8 *rawFileData;
    u8 *pixelData;
};

enum
{
    RESULT_BEST_SHOT_FILE_HEADER_SIZE = offsetof(ResultBestShotRecord, comment),
    RESULT_BEST_SHOT_FILE_HEADER_WITH_COMMENT_SIZE = offsetof(ResultBestShotRecord, valid),
};

enum { RESULT_SAVE_SLOT_COUNT = 120 };

struct ResultSaveData
{
    ScoreFileHeader *fileHeader; // Owns the loaded file or the default header.
    u8 *decompressedData;     // Owns the unpacked record stream.
    ScoreProfileRecord profile;
    SceneScoreRecord scoreEntries[RESULT_SAVE_SLOT_COUNT];
    ResultBestShotRecord bestShotRecords[RESULT_SAVE_SLOT_COUNT];

    ResultSaveData();
    ~ResultSaveData();
    i32 ParseScoreFile(); // A missing or rejected file gets a default header; always returns zero.
    void ResetBestShotRecord(i32 index);
    ZunResult WriteBestShotData();
    ZunResult LoadScenePreviewTexture(
        struct AnmLoaded *anm, i32 textureIndex, i32 sceneIndex);
    ZunResult LoadBestShotForScene(i32 group, i32 scene);
    i32 IsSceneGroupUnlocked(i32 group);
    i32 FindHighestUnlockedSceneGroup();
    i32 CountCapturedScenes();
    i32 CountCapturedScenesInGroup(i32 group);
    i32 GetSceneGroupAttemptCount(i32 group);
};

inline void ScoreProfileRecord::Initialize()
{
    this->recordHeader.magic = SCORE_PROFILE_RECORD_MAGIC;
    this->recordHeader.version = SCORE_PROFILE_RECORD_VERSION;
    this->recordHeader.size = sizeof(*this);
    strcpy(this->replayName, "        ");
    for (u32 i = 0; i < ARRAY_SIZE(this->replayLabels.randomWords); ++i)
        this->replayLabels.randomWords[i] = g_Rng.GetRandomU16();
}

inline void ResultSaveData::ResetBestShotRecord(i32 index)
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

typedef char ResultBestShotRecordSizeIs78[
    (sizeof(ResultBestShotRecord) == 0x78) ? 1 : -1];
typedef char ResultBestShotPayloadFormatSizeIs1[
    (sizeof(ResultBestShotPayloadFormat) == 1) ? 1 : -1];
typedef char ResultBestShotPixelFormatAt04[
    (offsetof(ResultBestShotRecord, payloadFormat) == 0x04 &&
     offsetof(ResultBestShotRecord, bytesPerPixel) == 0x05 &&
     offsetof(ResultBestShotRecord, writerGameVersion) == 0x0a &&
     offsetof(ResultBestShotRecord, slowRate) == 0x14) ? 1 : -1];
typedef char ResultSaveProfileAt08[
    (offsetof(ResultSaveData, profile) == 0x08) ? 1 : -1];
typedef char ResultSaveScoreEntriesAt460[
    (offsetof(ResultSaveData, scoreEntries) == 0x460) ? 1 : -1];
typedef char ResultSaveBestShotRecordsAt3160[
    (offsetof(ResultSaveData, bestShotRecords) == 0x3160) ? 1 : -1];
typedef char ResultSaveDataSizeIs69A0[
    (sizeof(ResultSaveData) == 0x69a0) ? 1 : -1];
typedef char ResultBestShotRecordCommentAt18[
    (offsetof(ResultBestShotRecord, comment) == 0x18) ? 1 : -1];
typedef char ResultBestShotRecordValidAt68[
    (offsetof(ResultBestShotRecord, valid) == 0x68) ? 1 : -1];
typedef char ResultBestShotRecordPhotoIndexAt6C[
    (offsetof(ResultBestShotRecord, photoIndex) == 0x6c) ? 1 : -1];
typedef char ResultBestShotRecordBuffersAt70[
    (offsetof(ResultBestShotRecord, rawFileData) == 0x70 &&
     offsetof(ResultBestShotRecord, pixelData) == 0x74) ? 1 : -1];

extern ResultSaveData *g_ResultSaveData;

} // namespace th095

#endif
