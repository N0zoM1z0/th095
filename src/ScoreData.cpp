#include "ScoreData.hpp"
#include "GameplayGlobals.hpp"

#include "Checksum.hpp"
#include "Main.hpp"
#include "SceneData.hpp"
#include "PhotoStage.hpp"

#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace th095
{

u8 *__fastcall CompressData(u8 *input, i32 inputSize, i32 *outputSize);

static inline u8 *AllocateScoreFileBuffer()
{
    i32 bufferCapacity = 0x200000;
    return reinterpret_cast<u8 *>(malloc(bufferCapacity));
}

ZunResult ResultSaveData::WriteBestShotData()
{
    // Declaration order matters inside one VC7.1 name bucket.
    u8 *photoData;
    i32 fileOffset;
    u8 *fileBuffer;
    char bestShotPath[0x100];
    i32 photoSize;
    u32 sceneIndex;
    i32 selectedIndex;
    u8 *uncompressed;
    u8 *compressedBody;
    SceneScoreRecord *scoreEntry;

    if (this->fileHeader == NULL)
    {
        return ZUN_ERROR;
    }

    _mkdir("bestshot");

    if (g_SelectedScene != NULL)
    {
        selectedIndex = g_SelectedScene->scoreEntryIndex;
        if (this->bestShotRecords[selectedIndex].valid != 0)
        {
            if (this->bestShotRecords[selectedIndex].photoIndex >=
                0)
            {
                g_PhotoStage->CapturePhotoPixels(
                    this->bestShotRecords[selectedIndex]
                        .photoIndex);
            }

            scoreEntry =
                &this->scoreEntries[selectedIndex];
            scoreEntry->recordHeader.magic = SCENE_SCORE_RECORD_MAGIC;
            scoreEntry->recordHeader.version = SCENE_SCORE_RECORD_VERSION;
            scoreEntry->recordHeader.size = sizeof(SceneScoreRecord);
            this->scoreEntries[selectedIndex]
                .bestShotChecksum =
                CalculateAlignedChecksum(
                    reinterpret_cast<i32 *>(
                        &this->bestShotRecords[selectedIndex]),
                    RESULT_BEST_SHOT_FILE_HEADER_SIZE) +
                CalculateAlignedChecksum(
                    reinterpret_cast<i32 *>(
                        this->bestShotRecords[selectedIndex]
                            .comment),
                    sizeof(this->bestShotRecords[0].comment)) +
                CalculateAlignedChecksum(
                    reinterpret_cast<i32 *>(
                        this->bestShotRecords[selectedIndex]
                            .pixelData),
                    this->bestShotRecords[selectedIndex].width *
                        this->bestShotRecords[selectedIndex]
                            .height *
                        this->bestShotRecords[selectedIndex]
                            .bytesPerPixel);

            if (g_SelectedScene->group != SCENE_EXTRA_GROUP)
            {
                sprintf(bestShotPath, "bestshot/bs_%.2d_%d.dat",
                        g_SelectedScene->group + 1,
                        g_SelectedScene->scene + 1);
            }
            else
            {
                sprintf(bestShotPath, "bestshot/bs_ex_%d.dat",
                        g_SelectedScene->scene + 1);
            }

            FileSystem::OpenWriteFile(bestShotPath);
            FileSystem::WriteToOpenFile(
                &this->bestShotRecords[selectedIndex],
                RESULT_BEST_SHOT_FILE_HEADER_SIZE);
            FileSystem::WriteToOpenFile(
                this->bestShotRecords[selectedIndex].comment,
                sizeof(this->bestShotRecords[0].comment));
            photoData = CompressData(
                this->bestShotRecords[selectedIndex].pixelData,
                this->bestShotRecords[selectedIndex].width *
                    this->bestShotRecords[selectedIndex].height *
                    this->bestShotRecords[selectedIndex]
                        .bytesPerPixel,
                &photoSize);
            FileSystem::WriteToOpenFile(photoData,
                                        photoSize);
            FileSystem::CloseWriteFile();
            this->bestShotRecords[selectedIndex].valid = 0;
            free(photoData);
            this->ResetBestShotRecord(selectedIndex);
        }
    }

    fileBuffer = AllocateScoreFileBuffer();
    fileOffset = 0;
    *reinterpret_cast<ScoreFileHeader *>(fileBuffer +
                                         fileOffset) =
        *this->fileHeader;
    fileOffset += sizeof(ScoreFileHeader);

    for (sceneIndex = 0;
         sceneIndex < ARRAY_SIZE(this->scoreEntries);
         sceneIndex++)
    {
        if (this->scoreEntries[sceneIndex].recordHeader.magic ==
            SCENE_SCORE_RECORD_MAGIC)
        {
            this->scoreEntries[sceneIndex].index = sceneIndex;
            this->scoreEntries[sceneIndex].recordHeader.checksum = 0;
            this->scoreEntries[sceneIndex].recordHeader.checksum =
                CalculateAlignedChecksum(
                    reinterpret_cast<i32 *>(
                        &this->scoreEntries[sceneIndex]),
                    sizeof(SceneScoreRecord));
            memcpy(fileBuffer + fileOffset,
                   &this->scoreEntries[sceneIndex],
                   sizeof(SceneScoreRecord));
            fileOffset += sizeof(SceneScoreRecord);
        }
    }

    this->profile.recordHeader.checksum = 0;
    this->profile.recordHeader.checksum = CalculateAlignedChecksum(
        reinterpret_cast<i32 *>(&this->profile), sizeof(this->profile));
    memcpy(fileBuffer + fileOffset, &this->profile,
           sizeof(this->profile));
    fileOffset += sizeof(this->profile);

    uncompressed = fileBuffer;
    this->fileHeader->uncompressedSize =
        fileOffset - sizeof(ScoreFileHeader);
    compressedBody = CompressData(
        uncompressed + sizeof(ScoreFileHeader),
        this->fileHeader->uncompressedSize,
        &this->fileHeader->compressedSize);
    this->fileHeader->fileSize =
        this->fileHeader->compressedSize + sizeof(ScoreFileHeader);
    FileSystem::Encrypt(
        compressedBody, this->fileHeader->compressedSize,
        SCORE_PAYLOAD_XOR_INITIAL, SCORE_PAYLOAD_XOR_STEP,
        SCORE_PAYLOAD_CHUNK_SIZE, this->fileHeader->compressedSize);

    if (FileSystem::OpenWriteFile("scoreth095.dat") != ZUN_SUCCESS)
    {
        return ZUN_ERROR;
    }
    FileSystem::WriteToOpenFile(this->fileHeader, sizeof(ScoreFileHeader));
    FileSystem::WriteToOpenFile(compressedBody,
                                this->fileHeader->compressedSize);
    FileSystem::CloseWriteFile();
    free(compressedBody);
    free(fileBuffer);
    return ZUN_SUCCESS;
}

} // namespace th095
