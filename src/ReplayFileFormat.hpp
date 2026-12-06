#ifndef TH095_REPLAY_FILE_FORMAT_HPP
#define TH095_REPLAY_FILE_FORMAT_HPP

#include "GameConfiguration.hpp"
#include "inttypes.hpp"

#include <stddef.h>

namespace th095
{

enum
{
    REPLAY_FILE_MAGIC = 0x72353974, // "t95r" on disk
    REPLAY_FILE_FORMAT_VERSION = 1,
    REPLAY_FILE_GAME_VERSION_102A = 0x102,
    REPLAY_USER_DATA_MAGIC = 0x52455355 // "USER" on disk
};

// Persistent replay container header. The game writer emits the complete
// 0x24-byte block. LoadReplay trusts the payload sizes directly and does not
// validate the writer metadata before allocation, decryption, or decompression.
struct ReplayFileHeader
{
    u32 magic;                       // +0x00
    u16 version;                     // +0x04, container format version
    u8 unknown006[0x06];             // writer leaves zero after header memset
    u32 userDataOffset;              // +0x0c, writer emits 0x24 + compressed payload size
    u32 gameVersion;                 // +0x10, independent of container version
    u8 unknown014[0x08];             // writer leaves zero after header memset
    u32 compressedPayloadSize;       // +0x1c
    u32 decompressedPayloadSize;     // +0x20
};

struct ReplayInputData
{
    u16 scoreEntryIndex;             // +0x00
    i8 sceneGroup;                   // +0x02
    i8 sceneIndex;                   // +0x03
    u16 rngSeed;                     // +0x04
    u8 unknown006;
    char replayName[9];              // +0x07, eight visible bytes plus NUL
    i32 timestamp;                   // +0x10
    i32 score;                       // +0x14
    GameConfiguration recordedConfiguration; // +0x18, copied from the active photo task
    f32 slowRate;                    // +0xe0
    u8 unknown0e4[0x0c];
    u32 inputStreamSize;              // +0xf0
    u32 fpsStreamSize;                // +0xf4
};

typedef char ReplayFileHeaderSizeIs24[
    (sizeof(ReplayFileHeader) == 0x24) ? 1 : -1];
typedef char ReplayInputDataReplayNameAt07[
    (offsetof(ReplayInputData, replayName) == 0x07 &&
     sizeof(((ReplayInputData *)0)->replayName) == 9) ? 1 : -1];
typedef char ReplayInputDataTimestampAt10[
    (offsetof(ReplayInputData, timestamp) == 0x10) ? 1 : -1];
typedef char ReplayInputDataConfigurationLayout[
    (offsetof(ReplayInputData, recordedConfiguration) == 0x18 &&
     offsetof(ReplayInputData, slowRate) == 0xe0) ? 1 : -1];
typedef char ReplayInputDataSizeIsF8[
    (sizeof(ReplayInputData) == 0xf8) ? 1 : -1];

// Input frames follow the decompressed header; FPS samples use a separate byte stream.
struct ReplayInputFrame
{
    u16 currentInput;
    u16 pressedInput;
    u16 releasedInput;
};

typedef char ReplayInputFrameSizeIs6[
    (sizeof(ReplayInputFrame) == 6 &&
     offsetof(ReplayInputFrame, pressedInput) == 2 &&
     offsetof(ReplayInputFrame, releasedInput) == 4) ? 1 : -1];

enum ReplayUserDataKind
{
    REPLAY_USER_DATA_SUMMARY = 0,
    REPLAY_USER_DATA_COMMENT = 1
};

// Each trailer chunk contains NUL-terminated text followed by alignment bytes.
struct ReplayUserDataHeader
{
    u32 magic;
    i32 chunkSize; // Includes this header, text, NUL and four-byte alignment.
    u8 kind;
    u8 padding[3];
};

typedef char ReplayUserDataHeaderLayout[
    (sizeof(ReplayUserDataHeader) == 0x0c &&
     offsetof(ReplayUserDataHeader, chunkSize) == 0x04 &&
     offsetof(ReplayUserDataHeader, kind) == 0x08) ? 1 : -1];

} // namespace th095

#endif
