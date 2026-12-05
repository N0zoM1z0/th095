#pragma once

#include "EclCallParameters.hpp"
#include "ZunResult.hpp"

#include <d3dx8math.h>
#include <stdlib.h>
#include <string.h>

namespace th095
{

struct EnemyEclContext;
struct PhotoEnemy;
struct PhotoEnemyTimelineInstruction;

// These 32-bit table entries hold offsets on disk and addresses after Load.
struct PhotoEnemyEclFileView
{
    u32 version;
    i16 subroutineCount;
    i16 timelineCount;
    u32 timelineOffsets[16];
    u32 subroutineOffsets[1];

    __forceinline const PhotoEnemyTimelineInstruction *GetTimeline(i32 index)
    {
        return reinterpret_cast<const PhotoEnemyTimelineInstruction *>(this->timelineOffsets[index]);
    }
};

typedef char PhotoEnemyEclFileSubroutinesAt48[
    (offsetof(PhotoEnemyEclFileView, subroutineOffsets) == 0x48) ? 1 : -1];

// Embeds the original vector storage. Its runtime use has not been established.
struct PhotoEclTimelineStorage
{
    u8 unknown000[0x100];
    D3DXVECTOR3 vectors[8];
};

struct PhotoEclManager
{
    PhotoEnemyEclFileView *eclFile;            // +0x000, owned allocation
    u32 *subroutineAddresses;                  // +0x004, inside eclFile
    PhotoEclTimelineStorage timelineStorage;   // +0x008
    EclCallParameters callParameters;          // +0x168

    PhotoEclManager()
    {
        memset(this, 0, sizeof(*this));
    }

    ~PhotoEclManager()
    {
        if (this->eclFile != NULL)
        {
            PhotoEnemyEclFileView *eclFile = this->eclFile;
            free(eclFile);
        }
    }

    ZunResult Load(char *path);
    ZunResult InitializeContext(
        EnemyEclContext *context, i16 subroutineId);
    ZunResult RunEcl(PhotoEnemy *enemy);
};

typedef char PhotoEnemyEclManagerSizeIs188[
    (sizeof(PhotoEclManager) == 0x188) ? 1 : -1];
typedef char PhotoEclManagerFileStorageLayout[
    (offsetof(PhotoEclManager, eclFile) == 0 &&
     offsetof(PhotoEclManager, subroutineAddresses) == 4 &&
     offsetof(PhotoEclManager, timelineStorage) == 8) ? 1 : -1];
typedef char PhotoEnemyEclManagerParametersAt168[
    (offsetof(PhotoEclManager, callParameters) == 0x168) ? 1 : -1];

} // namespace th095
