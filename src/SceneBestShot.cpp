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

// Stock VC7.1 ranks ordinary locals by identifier hash rather than source
// declaration order.  Keep the real path/input pair contiguous so the input
// field occupies the third shallow slot, while recordIndex remains a scalar:

ZunResult ResultSaveData::LoadBestShotForScene(i32 group, i32 scene)
{
    SceneBestShotIoLocals file;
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
        sprintf(file.path, "bestshot/bs_%.2d_%d.dat", group + 1, scene + 1);
    }
    else
    {
        sprintf(file.path, "bestshot/bs_ex_%d.dat", scene + 1);
    }

    if (!FileSystem::CheckIfFileAlreadyExists(file.path))
    {
        this->scoreEntries[recordIndex].scoreBreakdown.finalScore = 0;
        this->scoreEntries[recordIndex].captureTime = 0;
        return ZUN_ERROR;
    }

    this->bestShotRecords[recordIndex].rawFileData =
        FileSystem::OpenFile(file.path, &fileSize, FileSystem::FILE_OPEN_DISK_PATH);
    if (this->bestShotRecords[recordIndex].rawFileData == NULL)
        goto load_failed;
    {
        memcpy(&this->bestShotRecords[recordIndex],
               this->bestShotRecords[recordIndex].rawFileData,
               RESULT_BEST_SHOT_FILE_HEADER_SIZE);
        file.input = this->bestShotRecords[recordIndex].rawFileData +
                   RESULT_BEST_SHOT_FILE_HEADER_SIZE;
        this->bestShotRecords[recordIndex].pixelData =
            (u8 *)ZunMemory::Alloc(
                this->bestShotRecords[recordIndex].width *
                this->bestShotRecords[recordIndex].height *
                this->bestShotRecords[recordIndex].bytesPerPixel);

        if (this->bestShotRecords[recordIndex].payloadFormat ==
            RESULT_BEST_SHOT_PAYLOAD_COMPRESSED_PIXELS)
        {
            DecompressData(
                file.input, fileSize - RESULT_BEST_SHOT_FILE_HEADER_SIZE,
                this->bestShotRecords[recordIndex].pixelData,
                this->bestShotRecords[recordIndex].width *
                    this->bestShotRecords[recordIndex].height *
                    this->bestShotRecords[recordIndex].bytesPerPixel);
            memset(this->bestShotRecords[recordIndex].comment, 0,
                   sizeof(this->bestShotRecords[recordIndex].comment));
        }
        else
        {
            *reinterpret_cast<SceneBestShotCommentBlock *>(this->bestShotRecords[recordIndex].comment) =
                *reinterpret_cast<const SceneBestShotCommentBlock *>(file.input);
            file.input += sizeof(this->bestShotRecords[recordIndex].comment);
            DecompressData(
                file.input, fileSize - RESULT_BEST_SHOT_FILE_HEADER_WITH_COMMENT_SIZE,
                this->bestShotRecords[recordIndex].pixelData,
                this->bestShotRecords[recordIndex].width *
                    this->bestShotRecords[recordIndex].height *
                    this->bestShotRecords[recordIndex].bytesPerPixel);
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
                    this->bestShotRecords[recordIndex].bytesPerPixel))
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

} // namespace th095
