#include "ScoreData.hpp"
#include "Checksum.hpp"
#include "Decompress.hpp"
#include "Global.hpp"
#include "utils.hpp"
#include <stdlib.h>
#include <string.h>

namespace th095
{

i32 ResultSaveData::ParseScoreFile()
{
    size_t bufferSize;
    size_t headerSize;
    void *file;
    ScoreRecordHeader *record;
    i32 pending;
    u8 *compressedInput;

    if (this->fileHeader == NULL)
    {
initializeScoreFile:
        utils::DebugPrint("Init ScoreFile\n");
        if (this->fileHeader != NULL)
        {
            file = this->fileHeader;
            free(file);
        }
        headerSize = sizeof(ScoreFileHeader);
        this->fileHeader =
            reinterpret_cast<ScoreFileHeader *>(malloc(headerSize));
        memset(this->fileHeader, 0, sizeof(ScoreFileHeader));
        this->fileHeader->magic = SCORE_FILE_MAGIC;
        this->fileHeader->version = SCORE_FILE_VERSION;
        this->fileHeader->writerGameVersion = SCORE_FILE_GAME_VERSION_102A;
        goto finished;
    }
    else
    {
        if (this->fileHeader->magic != SCORE_FILE_MAGIC ||
            this->fileHeader->version != SCORE_FILE_VERSION)
        {
            utils::DebugPrint("error ScoreFile Version Error\n");
            goto initializeScoreFile;
        }

        FileSystem::Decrypt(
            reinterpret_cast<u8 *>(this->fileHeader) + sizeof(ScoreFileHeader),
            this->fileHeader->compressedSize,
            SCORE_PAYLOAD_XOR_INITIAL, SCORE_PAYLOAD_XOR_STEP,
            SCORE_PAYLOAD_CHUNK_SIZE, this->fileHeader->compressedSize);
        compressedInput =
            reinterpret_cast<u8 *>(this->fileHeader) + sizeof(ScoreFileHeader);
        bufferSize = this->fileHeader->uncompressedSize * 4;
        this->decompressedData =
            reinterpret_cast<u8 *>(malloc(bufferSize));
        DecompressData(compressedInput, this->fileHeader->compressedSize,
                       this->decompressedData, this->fileHeader->uncompressedSize);

        pending = this->fileHeader->uncompressedSize;
        record = reinterpret_cast<ScoreRecordHeader *>(
            this->decompressedData);
        while (pending > 0)
        {
            if (record->magic == SCENE_SCORE_RECORD_MAGIC)
            {
                if (record->version == SCENE_SCORE_RECORD_VERSION)
                {
                    if (CalculateAlignedChecksum(
                            reinterpret_cast<i32 *>(record),
                            sizeof(SceneScoreRecord)) -
                            record->checksum == record->checksum)
                    {
                        this->scoreEntries[
                            reinterpret_cast<SceneScoreRecord *>(
                                record)->index] =
                            *reinterpret_cast<SceneScoreRecord *>(
                                record);
                    }
                }
            }
            else if (record->magic == SCORE_PROFILE_RECORD_MAGIC)
            {
                if (record->version == SCORE_PROFILE_RECORD_VERSION)
                {
                    if (CalculateAlignedChecksum(
                            reinterpret_cast<i32 *>(record),
                            sizeof(ScoreProfileRecord)) -
                            record->checksum == record->checksum)
                    {
                        this->profile =
                            *reinterpret_cast<ScoreProfileRecord *>(record);
                    }
                }
            }
            else
            {
                utils::DebugPrint("error ScoreFile Data Error\n");
                goto initializeScoreFile;
            }

            pending -= record->size;
            if (pending < 0)
            {
                utils::DebugPrint("error ScoreFile Data Error\n");
                goto initializeScoreFile;
            }
            record = reinterpret_cast<ScoreRecordHeader *>(
                reinterpret_cast<u8 *>(record) + record->size);
        }
    }

finished:
    return 0;
}

} // namespace th095
