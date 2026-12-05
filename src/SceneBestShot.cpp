#include "SceneSelect.hpp"
#include "FileOpenSource.hpp"

#include "Checksum.hpp"
#include "Decompress.hpp"
#include "Global.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace th095
{

struct SceneBestShotCommentBlock { u32 words[20]; };

struct SceneBestShotIoLocals
{
    char path[MAX_PATH];
    u8 *input;
};

typedef char SceneBestShotIoLocalsSizeIs108[
    (sizeof(SceneBestShotIoLocals) == 0x108) ? 1 : -1];

// The target keeps the pixel-allocation size temporary and hidden receiver
// eight bytes deeper than the four real loader locals.  This phase belongs
// only to the inlined pixel allocator; 0-byte and aggregate-wide controls
// preserve the wrong compiler-home class.
static __forceinline u8 *SceneBestShotPixelAlloc(size_t size)
{
    u8 compilerStorage[8];
    return reinterpret_cast<u8 *>(malloc(size));
}

// Stock VC7.1 ranks ordinary locals by identifier hash rather than source
// declaration order.  Keep the real path/input pair contiguous so the input
// field occupies the third shallow slot, while recordIndex remains a scalar:
// that distinction makes VC7 preserve recordIndex * 0x78 in ESI across malloc.
#define io iLocal11
#define recordIndex averagedPanLocal12
#define fileSize restartCommandProcessingLocal05

ZunResult ResultSaveData::LoadBestShotForScene(i32 group, i32 scene)
{
    SceneBestShotIoLocals io;
    i32 recordIndex;
    i32 fileSize;
    recordIndex = g_SceneGroups[group][scene].scoreEntryIndex;

    if (this->scoreEntries[recordIndex].captureTime == 0)
    {
        return ZUN_ERROR;
    }

    this->ResetBestShotRecord(recordIndex);

    if (group != SCENE_EXTRA_GROUP)
    {
        sprintf(io.path, "bestshot/bs_%.2d_%d.dat", group + 1, scene + 1);
    }
    else
    {
        sprintf(io.path, "bestshot/bs_ex_%d.dat", scene + 1);
    }

    if (!FileSystem::CheckIfFileAlreadyExists(io.path))
    {
        this->scoreEntries[recordIndex].scoreBreakdown.finalScore = 0;
        this->scoreEntries[recordIndex].captureTime = 0;
        return ZUN_ERROR;
    }

    this->bestShotRecords[recordIndex].rawFileData =
        FileSystem::OpenFile(io.path, &fileSize, FileSystem::FILE_OPEN_DISK_PATH);
    if (this->bestShotRecords[recordIndex].rawFileData == NULL)
        goto load_failed;
    {
        memcpy(&this->bestShotRecords[recordIndex],
               this->bestShotRecords[recordIndex].rawFileData,
               RESULT_BEST_SHOT_FILE_HEADER_SIZE);
        io.input = this->bestShotRecords[recordIndex].rawFileData +
                   RESULT_BEST_SHOT_FILE_HEADER_SIZE;
        this->bestShotRecords[recordIndex].pixelData =
            SceneBestShotPixelAlloc(
                this->bestShotRecords[recordIndex].width *
                this->bestShotRecords[recordIndex].height *
                this->bestShotRecords[recordIndex].componentCount);

        if (this->bestShotRecords[recordIndex].payloadFormat ==
            RESULT_BEST_SHOT_PAYLOAD_COMPRESSED_PIXELS)
        {
            DecompressData(
                io.input, fileSize - RESULT_BEST_SHOT_FILE_HEADER_SIZE,
                this->bestShotRecords[recordIndex].pixelData,
                this->bestShotRecords[recordIndex].width *
                    this->bestShotRecords[recordIndex].height *
                    this->bestShotRecords[recordIndex].componentCount);
            memset(this->bestShotRecords[recordIndex].comment, 0,
                   sizeof(this->bestShotRecords[recordIndex].comment));
        }
        else
        {
            *reinterpret_cast<SceneBestShotCommentBlock *>(this->bestShotRecords[recordIndex].comment) =
                *reinterpret_cast<const SceneBestShotCommentBlock *>(io.input);
            io.input += sizeof(this->bestShotRecords[recordIndex].comment);
            DecompressData(
                io.input, fileSize - RESULT_BEST_SHOT_FILE_HEADER_WITH_COMMENT_SIZE,
                this->bestShotRecords[recordIndex].pixelData,
                this->bestShotRecords[recordIndex].width *
                    this->bestShotRecords[recordIndex].height *
                    this->bestShotRecords[recordIndex].componentCount);
        }

        if (this->scoreEntries[recordIndex].bestShotChecksum !=
            CalculateAlignedChecksum(
                reinterpret_cast<i32 *>(&this->bestShotRecords[recordIndex]),
                RESULT_BEST_SHOT_FILE_HEADER_SIZE) +
            CalculateAlignedChecksum(
                reinterpret_cast<i32 *>(this->bestShotRecords[recordIndex].comment),
                sizeof(this->bestShotRecords[recordIndex].comment)) +
            CalculateAlignedChecksum(
                reinterpret_cast<i32 *>(this->bestShotRecords[recordIndex].pixelData),
                this->bestShotRecords[recordIndex].width *
                    this->bestShotRecords[recordIndex].height *
                    this->bestShotRecords[recordIndex].componentCount))
        {
            utils::DebugPrint("Best Shot Sum Check Error\n");
        }
        else
        {
            this->bestShotRecords[recordIndex].componentsLoaded = 1;
            return ZUN_SUCCESS;
        }
    }
load_failed:
    this->bestShotRecords[recordIndex].componentsLoaded = 0;
    return ZUN_ERROR;
}
#undef fileSize
#undef recordIndex
#undef io

} // namespace th095
