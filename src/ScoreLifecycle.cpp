#include "Rng.hpp"
#include "FileOpenSource.hpp"
#include "ScoreData.hpp"
#include <windows.h>
#include <stddef.h>
#include <string.h>

namespace th095
{

ResultSaveData *g_ResultSaveData;

// FUNCTION: TH095 0x004354B0.
ResultSaveData::ResultSaveData()
{
    i32 fileSize;

    memset(this, 0, sizeof(*this));
    this->fileHeader = reinterpret_cast<ScoreFileHeader *>(FileSystem::OpenFile(
        "scoreth095.dat", &fileSize, FileSystem::FILE_OPEN_DISK_PATH));
    this->profile.Initialize();
    this->ParseScoreFile();
}

// FUNCTION: TH095 0x00435580.
ResultSaveData::~ResultSaveData()
{
    u32 index;
    void *rawFileData;
    void *decompressedData;

    if (this->fileHeader != NULL)
    {
        rawFileData = this->fileHeader;
        free(rawFileData);
    }
    if (this->decompressedData != NULL)
    {
        decompressedData = this->decompressedData;
        free(decompressedData);
    }
    for (index = 0; index < RESULT_SAVE_SLOT_COUNT; ++index)
        this->ResetBestShotRecord(index);
}

// FUNCTION: TH095 0x004355F0.
void InitializeScoreData()
{
    g_ResultSaveData = new ResultSaveData();
}

// FUNCTION: TH095 0x00435660.
void ReleaseScoreData()
{
    if (g_ResultSaveData != NULL)
    {
        delete g_ResultSaveData;
        g_ResultSaveData = NULL;
    }
    g_ResultSaveData = NULL;
}

} // namespace th095
