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
    struct ScoreLoadState
    {
        size_t allocationSize;
        size_t headerSize;
        void *ownedFile;
        ScoreRecordHeader *cursor;
        i32 remaining;
        u8 *compressedInput;
    } locals;

    if (this->fileHeader == NULL)
    {
initializeScoreFile:
        utils::DebugPrint("Init ScoreFile\n");
        if (this->fileHeader != NULL)
        {
            locals.ownedFile = this->fileHeader;
            free(locals.ownedFile);
        }
        locals.headerSize = sizeof(ScoreFileHeader);
        this->fileHeader =
            reinterpret_cast<ScoreFileHeader *>(malloc(locals.headerSize));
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
        locals.compressedInput =
            reinterpret_cast<u8 *>(this->fileHeader) + sizeof(ScoreFileHeader);
        locals.allocationSize = this->fileHeader->uncompressedSize * 4;
        this->decompressedData =
            reinterpret_cast<u8 *>(malloc(locals.allocationSize));
        DecompressData(locals.compressedInput, this->fileHeader->compressedSize,
                       this->decompressedData, this->fileHeader->uncompressedSize);

        locals.remaining = this->fileHeader->uncompressedSize;
        locals.cursor = reinterpret_cast<ScoreRecordHeader *>(
            this->decompressedData);
        while (locals.remaining > 0)
        {
            if (locals.cursor->magic == SCENE_SCORE_RECORD_MAGIC)
            {
                if (locals.cursor->version == SCENE_SCORE_RECORD_VERSION)
                {
                    if (CalculateAlignedChecksum(
                            reinterpret_cast<i32 *>(locals.cursor),
                            sizeof(SceneScoreRecord)) -
                            locals.cursor->checksum == locals.cursor->checksum)
                    {
                        this->scoreEntries[
                            reinterpret_cast<SceneScoreRecord *>(
                                locals.cursor)->index] =
                            *reinterpret_cast<SceneScoreRecord *>(
                                locals.cursor);
                    }
                }
            }
            else if (locals.cursor->magic == SCORE_PROFILE_RECORD_MAGIC)
            {
                if (locals.cursor->version == SCORE_PROFILE_RECORD_VERSION)
                {
                    if (CalculateAlignedChecksum(
                            reinterpret_cast<i32 *>(locals.cursor),
                            sizeof(ScoreProfileRecord)) -
                            locals.cursor->checksum == locals.cursor->checksum)
                    {
                        this->profile =
                            *reinterpret_cast<ScoreProfileRecord *>(locals.cursor);
                    }
                }
            }
            else
            {
                utils::DebugPrint("error ScoreFile Data Error\n");
                goto initializeScoreFile;
            }

            locals.remaining -= locals.cursor->size;
            if (locals.remaining < 0)
            {
                utils::DebugPrint("error ScoreFile Data Error\n");
                goto initializeScoreFile;
            }
            locals.cursor = reinterpret_cast<ScoreRecordHeader *>(
                reinterpret_cast<u8 *>(locals.cursor) + locals.cursor->size);
        }
    }

finished:
    return 0;
}

} // namespace th095
