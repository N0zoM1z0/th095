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
        ScoreRecordHeaderView *cursor;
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
        this->fileHeader->unknown00c = 0x102;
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
            0xac, 0x35, 0x10, this->fileHeader->compressedSize);
        locals.compressedInput =
            reinterpret_cast<u8 *>(this->fileHeader) + sizeof(ScoreFileHeader);
        locals.allocationSize = this->fileHeader->uncompressedSize * 4;
        this->decompressedData =
            reinterpret_cast<u8 *>(malloc(locals.allocationSize));
        DecompressData(locals.compressedInput, this->fileHeader->compressedSize,
                       this->decompressedData, this->fileHeader->uncompressedSize);

        locals.remaining = this->fileHeader->uncompressedSize;
        locals.cursor = reinterpret_cast<ScoreRecordHeaderView *>(
            this->decompressedData);
        while (locals.remaining > 0)
        {
            if (locals.cursor->magic == SCENE_SCORE_RECORD_MAGIC)
            {
                if (locals.cursor->version == SCENE_SCORE_RECORD_VERSION)
                {
                    if (CalculateAlignedChecksum(
                            reinterpret_cast<i32 *>(locals.cursor),
                            sizeof(ResultScoreEntryView)) -
                            locals.cursor->checksum == locals.cursor->checksum)
                    {
                        this->scoreEntries[
                            reinterpret_cast<ResultScoreEntryView *>(
                                locals.cursor)->index] =
                            *reinterpret_cast<ResultScoreEntryView *>(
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
                            sizeof(ScoreProfileView)) -
                            locals.cursor->checksum == locals.cursor->checksum)
                    {
                        this->profile =
                            *reinterpret_cast<ScoreProfileView *>(locals.cursor);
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
            locals.cursor = reinterpret_cast<ScoreRecordHeaderView *>(
                reinterpret_cast<u8 *>(locals.cursor) + locals.cursor->size);
        }
    }

finished:
    return 0;
}

} // namespace th095
