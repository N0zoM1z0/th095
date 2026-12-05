#pragma once

#include "inttypes.hpp"
#include "PhotoScoreBreakdown.hpp"
#include <stddef.h>

namespace th095
{

enum
{
    SCORE_FILE_MAGIC = 0x35394854,
    SCORE_FILE_VERSION = 2,
    SCORE_FILE_GAME_VERSION_102A = 0x102,
    SCORE_PAYLOAD_XOR_INITIAL = 0xac,
    SCORE_PAYLOAD_XOR_STEP = 0x35,
    SCORE_PAYLOAD_CHUNK_SIZE = 0x10,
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
    u32 writerGameVersion; // Preserved on save; not checked by ParseScoreFile.
    i32 compressedSize;
    i32 uncompressedSize;
};

struct ScoreRecordHeader
{
    u16 magic;
    u16 version;
    u32 size;
    i32 checksum;
};

typedef char ScoreRecordHeaderSizeIs0C[
    (sizeof(ScoreRecordHeader) == 0x0c) ? 1 : -1];

struct SceneScoreRecordFlagBits
{
    u32 captured : 1;
    u32 bestShotLocked : 1;
    u32 unknownFlags : 30;
};

// Complete SC record: copied between the stream and ResultSaveData's scene array.
struct SceneScoreRecord
{
    ScoreRecordHeader recordHeader;
    i32 index;
    i32 score;
    u8 unknown014[0x18 - 0x14];
    PhotoScoreBreakdown scoreBreakdown;
    u8 unknown038[4];
    i32 captureTime;
    i32 bestShotChecksum;
    u32 attemptCount;
    f32 highScoreSlowRate;
    f32 bestShotSlowRate;
    union
    {
        u32 flags;
        SceneScoreRecordFlagBits flagBits;
    };
    u8 unknown054[0x60 - 0x54];
};

struct ScoreProfileRandomFill
{
    u8 nextScenePrefix[8];
    u16 randomWords[512];
};

typedef char ScoreProfileRandomFillSizeIs408[
    (sizeof(ScoreProfileRandomFill) == 0x408) ? 1 : -1];
typedef char ScoreProfileRandomFillWordsAt8[
    (offsetof(ScoreProfileRandomFill, randomWords) == 8) ? 1 : -1];

// Complete ST record, including the shared cursor/RNG byte range.
struct ScoreProfileRecord
{
    ScoreRecordHeader recordHeader;
    char replayName[9];
    u8 unknown015;
    i16 lastSelectedGroup;
    i16 lastSelectedScene;
    union
    {
        // The RNG fill starts eight bytes into this union. The replay label
        // cursors for groups 8 through 10 write the same first three bytes.
        u8 nextSceneByGroup[11];
        ScoreProfileRandomFill randomFill;
    };
    u8 tail[0x36];

    void Initialize();
};
typedef char ScoreProfileSizeIs458[(sizeof(ScoreProfileRecord) == 0x458) ? 1 : -1];
typedef char ScoreProfileRecordHeaderAt00[
    (offsetof(ScoreProfileRecord, recordHeader) == 0x00) ? 1 : -1];
typedef char ScoreProfileReplayNameAt0C[
    (offsetof(ScoreProfileRecord, replayName) == 0x0c) ? 1 : -1];
typedef char ScoreProfileSelectionAt16[
    (offsetof(ScoreProfileRecord, lastSelectedGroup) == 0x16 &&
     offsetof(ScoreProfileRecord, lastSelectedScene) == 0x18) ? 1 : -1];
typedef char ScoreProfileNextSceneAt1A[
    (offsetof(ScoreProfileRecord, nextSceneByGroup) == 0x1a &&
     offsetof(ScoreProfileRecord, randomFill) == 0x1a) ? 1 : -1];

typedef char ScoreFileHeaderSizeIs18[
    (sizeof(ScoreFileHeader) == 0x18) ? 1 : -1];
typedef char ScoreFileHeaderVersionAt08[
    (offsetof(ScoreFileHeader, version) == 0x08 &&
     offsetof(ScoreFileHeader, writerGameVersion) == 0x0c) ? 1 : -1];
typedef char SceneScoreRecordHeaderAt00[
    (offsetof(SceneScoreRecord, recordHeader) == 0x00 &&
     offsetof(SceneScoreRecord, index) == 0x0c) ? 1 : -1];
typedef char SceneScoreRecordFlagsAt50[
    (sizeof(SceneScoreRecordFlagBits) == 4 &&
     offsetof(SceneScoreRecord, flagBits) == 0x50) ? 1 : -1];
typedef char SceneScoreRecordSizeIs60[
    (sizeof(SceneScoreRecord) == 0x60) ? 1 : -1];
typedef char SceneScoreRecordScoreBreakdownAt18[
    (offsetof(SceneScoreRecord, scoreBreakdown) == 0x18) ? 1 : -1];
typedef char SceneScoreRecordScoreAt10[
    (offsetof(SceneScoreRecord, score) == 0x10) ? 1 : -1];
typedef char SceneScoreRecordCaptureTimeAt3C[
    (offsetof(SceneScoreRecord, captureTime) == 0x3c) ? 1 : -1];
typedef char SceneScoreRecordAttemptCountAt44[
    (offsetof(SceneScoreRecord, attemptCount) == 0x44) ? 1 : -1];
typedef char SceneScoreRecordHighScoreSlowRateAt48[
    (offsetof(SceneScoreRecord, highScoreSlowRate) == 0x48) ? 1 : -1];
typedef char SceneScoreRecordBestShotSlowRateAt4C[
    (offsetof(SceneScoreRecord, bestShotSlowRate) == 0x4c) ? 1 : -1];
typedef char SceneScoreRecordUnknown038At38[
    (offsetof(SceneScoreRecord, unknown038) == 0x38) ? 1 : -1];

} // namespace th095
