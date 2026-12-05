#ifndef TH095_SCORE_DATA_HPP
#define TH095_SCORE_DATA_HPP

#include "Global.hpp"
#include "PhotoScoreBreakdown.hpp"
#include <time.h>

namespace th095
{

enum
{
    SCORE_FILE_MAGIC = 0x35394854,
    SCORE_FILE_VERSION = 2,
    SCENE_SCORE_RECORD_MAGIC = 0x4353,
    SCENE_SCORE_RECORD_VERSION = 1,
    SCORE_PROFILE_RECORD_MAGIC = 0x5453,
    SCORE_PROFILE_RECORD_VERSION = 0,
};

struct ScoreFileHeader
{
    u32 magic;
    u32 fileSize;
    u16 version;
    u16 unknown00a;
    u32 unknown00c;
    i32 compressedSize;
    i32 uncompressedSize;
};

struct ScoreRecordHeaderView
{
    u16 magic;
    u16 version;
    u32 size;
    i32 checksum;
};

typedef char ScoreRecordHeaderSizeIs0C[
    (sizeof(ScoreRecordHeaderView) == 0x0c) ? 1 : -1];

typedef u8 ResultBestShotPayloadFormat;
enum ResultBestShotPayloadFormatValue
{
    RESULT_BEST_SHOT_PAYLOAD_COMPRESSED_PIXELS = 1,
    RESULT_BEST_SHOT_PAYLOAD_COMMENT_AND_COMPRESSED_PIXELS = 2,
};

// The file prefix ends before comment; the optional comment ends before valid.
// The tail is runtime-only and owns the file and decoded pixel buffers.
struct ResultBestShotRecord
{
    u32 magic;
    ResultBestShotPayloadFormat payloadFormat;
    u8 componentCount;
    u16 group;
    u16 scene;
    u16 version;
    u16 width;
    u16 height;
    i32 score;
    union
    {
        u8 unknown014[4];
        f32 slowRate;
    };
    char comment[0x50];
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

struct ResultScoreEntryFlagBits
{
    u32 captured : 1;
    u32 bestShotLocked : 1;
    u32 unknownFlags : 30;
};

struct ResultScoreEntryView
{
    u16 magic;
    u16 version;
    u32 size;
    i32 checksum;
    i32 index;
    i32 score;
    u8 unknown014[0x18 - 0x14];
    union
    {
        i32 detailScore;
        PhotoScoreBreakdownView scoreBreakdown;
    };
    u8 unknown038[4];
    i32 captureTime;
    i32 bestShotChecksum;
    u32 attemptCount;
    f32 highScoreSlowRate;
    f32 bestShotSlowRate;
    union
    {
        u32 flags;
        ResultScoreEntryFlagBits flagBits;
    };
    u8 unknown054[0x60 - 0x54];
};

struct ScoreProfileRandomFillView
{
    u8 nextScenePrefix[8];
    u16 randomWords[512];
};

typedef char ScoreProfileRandomFillSizeIs408[
    (sizeof(ScoreProfileRandomFillView) == 0x408) ? 1 : -1];
typedef char ScoreProfileRandomFillWordsAt8[
    (offsetof(ScoreProfileRandomFillView, randomWords) == 8) ? 1 : -1];

struct ScoreProfileView
{
    ScoreRecordHeaderView recordHeader;
    char replayName[9];
    u8 unknown015;
    i16 lastSelectedGroup;
    i16 lastSelectedScene;
    union
    {
        // The last three saved scene selectors overlap the RNG word fill.
        u8 nextSceneByGroup[11];
        ScoreProfileRandomFillView randomFill;
    };
    u8 tail[0x36];

    void Initialize();
};
typedef char ScoreProfileSizeIs458[(sizeof(ScoreProfileView) == 0x458) ? 1 : -1];
typedef char ScoreProfileRecordHeaderAt00[
    (offsetof(ScoreProfileView, recordHeader) == 0x00) ? 1 : -1];
typedef char ScoreProfileReplayNameAt0C[
    (offsetof(ScoreProfileView, replayName) == 0x0c) ? 1 : -1];
typedef char ScoreProfileSelectionAt16[
    (offsetof(ScoreProfileView, lastSelectedGroup) == 0x16 &&
     offsetof(ScoreProfileView, lastSelectedScene) == 0x18) ? 1 : -1];
typedef char ScoreProfileNextSceneAt1A[
    (offsetof(ScoreProfileView, nextSceneByGroup) == 0x1a &&
     offsetof(ScoreProfileView, randomFill) == 0x1a) ? 1 : -1];

enum { RESULT_SAVE_SLOT_COUNT = 120 };

struct ResultSaveData
{
    ScoreFileHeader *fileHeader; // Owns the loaded file or the default header.
    u8 *decompressedData;     // Owns the unpacked record stream.
    ScoreProfileView profile;
    ResultScoreEntryView scoreEntries[RESULT_SAVE_SLOT_COUNT];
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

typedef char ScoreFileHeaderSizeIs18[
    (sizeof(ScoreFileHeader) == 0x18) ? 1 : -1];
typedef char ScoreFileHeaderVersionAt08[
    (offsetof(ScoreFileHeader, version) == 0x08) ? 1 : -1];
typedef char ResultBestShotRecordSizeIs78[
    (sizeof(ResultBestShotRecord) == 0x78) ? 1 : -1];
typedef char ResultBestShotPayloadFormatSizeIs1[
    (sizeof(ResultBestShotPayloadFormat) == 1) ? 1 : -1];
typedef char ResultBestShotPayloadFormatAt04[
    (offsetof(ResultBestShotRecord, payloadFormat) == 0x04) ? 1 : -1];
typedef char ResultScoreEntryFlagsAt50[
    (sizeof(ResultScoreEntryFlagBits) == 4 &&
     offsetof(ResultScoreEntryView, flagBits) == 0x50) ? 1 : -1];
typedef char ResultScoreEntrySizeIs60[
    (sizeof(ResultScoreEntryView) == 0x60) ? 1 : -1];
typedef char ResultScoreEntryScoreBreakdownAt18[
    (offsetof(ResultScoreEntryView, scoreBreakdown) == 0x18) ? 1 : -1];
typedef char ResultScoreEntryScoreAt10[
    (offsetof(ResultScoreEntryView, score) == 0x10) ? 1 : -1];
typedef char ResultScoreEntryCaptureTimeAt3C[
    (offsetof(ResultScoreEntryView, captureTime) == 0x3c) ? 1 : -1];
typedef char ResultScoreEntryAttemptCountAt44[
    (offsetof(ResultScoreEntryView, attemptCount) == 0x44) ? 1 : -1];
typedef char ResultScoreEntryHighScoreSlowRateAt48[
    (offsetof(ResultScoreEntryView, highScoreSlowRate) == 0x48) ? 1 : -1];
typedef char ResultScoreEntryBestShotSlowRateAt4C[
    (offsetof(ResultScoreEntryView, bestShotSlowRate) == 0x4c) ? 1 : -1];
typedef char ResultScoreEntryUnknown038At38[
    (offsetof(ResultScoreEntryView, unknown038) == 0x38) ? 1 : -1];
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
