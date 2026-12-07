#pragma once

#include "EclCallParameters.hpp"
#include "PhotoEclFile.hpp"
#include "ZunResult.hpp"

#include <d3dx8math.h>
#include <stdlib.h>
#include <string.h>

namespace th095
{

struct EclRawInstruction;
struct EnemyEclContext;
struct PhotoEnemy;

// Embeds the original vector storage. Its runtime use has not been established.
struct PhotoEclTimelineStorage
{
    u8 unknown000[0x100];
    D3DXVECTOR3 vectors[8];
};

struct PhotoEclManager
{
    PhotoEclFile *eclFile;                   // +0x000, owned allocation
    u32 *loadedSubroutineLocations;         // +0x004, borrows rebased words in eclFile
    PhotoEclTimelineStorage timelineStorage; // +0x008
    EclCallParameters callParameters;       // +0x168

    PhotoEclManager()
    {
        memset(this, 0, sizeof(*this));
    }

    ~PhotoEclManager()
    {
        if (this->eclFile != NULL)
        {
            PhotoEclFile *eclFile = this->eclFile;
            free(eclFile);
        }
    }

    ZunResult Load(const char *path);
    ZunResult InitializeContext(
        EnemyEclContext *context, i16 subroutineId);
    ZunResult RunEcl(PhotoEnemy *enemy);
};

typedef char PhotoEnemyEclManagerSizeIs188[
    (sizeof(PhotoEclManager) == 0x188) ? 1 : -1];
typedef char PhotoEclManagerFileStorageLayout[
    (offsetof(PhotoEclManager, eclFile) == 0 &&
     offsetof(PhotoEclManager, loadedSubroutineLocations) == 4 &&
     offsetof(PhotoEclManager, timelineStorage) == 8) ? 1 : -1];
typedef char PhotoEnemyEclManagerParametersAt168[
    (offsetof(PhotoEclManager, callParameters) == 0x168) ? 1 : -1];

} // namespace th095
