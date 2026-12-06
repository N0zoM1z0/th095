#include "ReplayManager.hpp"
#include "FileOpenSource.hpp"
#include "FrontEndLocalTime.hpp"
#include "PhotoGameTask.hpp"
#include "AsciiManager.hpp"
#include "ControllerInputSlot.hpp"
#include "Decompress.hpp"
#include "FileSystemApi.hpp"
#include "GameplayGlobals.hpp"
#include "ReplayPlayback.hpp"
#include "Rng.hpp"
#include "SceneData.hpp"
#include "SupervisorRuntime.hpp"
#include "ZunColor.hpp"
#include "ZunMath.hpp"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <direct.h>

namespace th095
{

DIFFABLE_STATIC(ReplayManager *, g_ReplayManager);
ReplayPlaybackSource g_ReplayUsesArchive;
char g_SelectedReplayPath[0x100];

namespace ReplayFile
{
i32 Open(char *path);
void *Read(u32 size);
} // namespace ReplayFile

u8 *__fastcall CompressData(u8 *input, i32 inputSize, i32 *outputSize);

// The replay writer wraps the LZSS payload with the inner transform first;
// the loader removes the outer transform first. Neither pass covers the header.
enum
{
    REPLAY_PAYLOAD_INNER_XOR_INITIAL = 0x3d,
    REPLAY_PAYLOAD_INNER_XOR_STEP = 0x7a,
    REPLAY_PAYLOAD_INNER_CHUNK_SIZE = 0x80,
    REPLAY_PAYLOAD_OUTER_XOR_INITIAL = 0xaa,
    REPLAY_PAYLOAD_OUTER_XOR_STEP = 0xe1,
    REPLAY_PAYLOAD_OUTER_CHUNK_SIZE = 0x400
};

enum
{
    REPLAY_RECORDING_FPS_ALLOCATION_SIZE = 0x11940,
    REPLAY_FPS_SAMPLE_INTERVAL = 30,
    REPLAY_FPS_SAMPLE_MAX = 0xff,
    REPLAY_FPS_DISPLAY_LOW_CUTOFF = 30,
    REPLAY_FPS_DISPLAY_NORMAL_CUTOFF = 50
};

static const D3DCOLOR REPLAY_FPS_DISPLAY_LOW_COLOR = 0xff5050ff;
static const D3DCOLOR REPLAY_FPS_DISPLAY_MID_COLOR = 0xffa0a0ff;

struct ReplayInitializeScratch
{
    u16 unused000;
    u16 rngSeed;
    u32 fpsSize;
    u32 inputSize;
    u32 headerSize;

    ReplayInitializeScratch()
    {
    }
};

struct ReplayLoadLocals
{
    u32 allocationSize;
    i32 fileSize;
    char fullPath[0x100];
    ReplayInputData *inputData;
    u8 *compressedData;
};

struct ReplayWriteLocals
{
    i32 totalStreamSize;
    tm *localTime;
    ReplayUserDataHeader *userDataHeader;
    u8 *userData;
    char *userDataCursor;
    i32 i;
    char fullPath[0x100];
    ReplayInputData *inputData;
    i32 compressedSize;
    u8 *uncompressedData;
    u8 *compressedData;
};

ReplayManager::ReplayManager()
{
    utils::DebugPrint("initialize ReplayInf\n");
    memset(this, 0, sizeof(ReplayManager));
}

ZunResult ReplayManager::Initialize(i32 mode, char *path)
{
    ReplayInitializeScratch scratch;

    this->mode = static_cast<ReplayManagerMode>(mode);
    if (this->mode == REPLAY_MANAGER_RECORD)
    {
        g_ReplayManager = this;
        scratch.headerSize = sizeof(ReplayFileHeader);
        this->ownedFileHeader = (ReplayFileHeader *)malloc(scratch.headerSize);
        scratch.inputSize = REPLAY_RECORDING_INPUT_ALLOCATION_SIZE;
        this->ownedInputData = (ReplayInputData *)malloc(scratch.inputSize);
        scratch.fpsSize = REPLAY_RECORDING_FPS_ALLOCATION_SIZE;
        this->fpsStreamBase = (u8 *)malloc(scratch.fpsSize);

        memset(this->ownedFileHeader, 0, sizeof(ReplayFileHeader));
        memset(this->ownedInputData, 0, REPLAY_RECORDING_INPUT_ALLOCATION_SIZE);
        memset(this->fpsStreamBase, 0, REPLAY_RECORDING_FPS_ALLOCATION_SIZE);

        this->ownedFileHeader->magic = REPLAY_FILE_MAGIC;
        this->ownedFileHeader->version = REPLAY_FILE_FORMAT_VERSION;
        this->ownedFileHeader->gameVersion = REPLAY_FILE_GAME_VERSION_102A;

        this->activeInputData = this->ownedInputData;
        this->inputCursor = reinterpret_cast<ReplayInputFrame *>(
            this->activeInputData + 1);
        this->fpsCursor = this->fpsStreamBase;

        this->activeInputData->scoreEntryIndex = static_cast<u16>(g_SelectedScene->scoreEntryIndex);
        this->activeInputData->sceneGroup = static_cast<i8>(g_SelectedScene->group);
        this->activeInputData->sceneIndex =
            static_cast<i8>(g_SelectedScene->scene);
        memcpy(&this->activeInputData->recordedConfiguration,
               &g_ActivePhotoGameTask->runtimeConfig,
               sizeof(this->activeInputData->recordedConfiguration));
        this->activeInputData->rngSeed = g_Rng.seed;
    }
    else if (this->mode == REPLAY_MANAGER_PLAYBACK)
    {
        g_ReplayManager = this;
        if (this->LoadReplay(path) != ZUN_SUCCESS)
        {
            return ZUN_ERROR;
        }

        this->activeInputData = this->ownedInputData;
        this->inputCursor = reinterpret_cast<ReplayInputFrame *>(
            this->activeInputData + 1);
        this->fpsCursor = this->fpsStreamBase;
        scratch.rngSeed = this->activeInputData->rngSeed;
        g_Rng.seed = scratch.rngSeed;
        g_SelectedScene =
            g_SceneGroups[this->activeInputData->sceneGroup] +
            this->activeInputData->sceneIndex;
        memcpy(&g_ActivePhotoGameTask->runtimeConfig,
               &this->activeInputData->recordedConfiguration,
               sizeof(this->activeInputData->recordedConfiguration));
    }
    else if (this->mode == REPLAY_MANAGER_LOAD_ONLY)
    {
        if (this->LoadReplay(path) != ZUN_SUCCESS)
        {
            return ZUN_ERROR;
        }
        this->activeInputData = this->ownedInputData;
    }
    return ZUN_SUCCESS;
}

ZunResult ReplayManager::LoadReplay(char *path)
{
    ReplayLoadLocals locals;

    locals.compressedData = NULL;
    strcpy(this->path, path);

    if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
    {
        sprintf(locals.fullPath, "replay/%s", path);
        if (!FileSystem::CheckIfFileAlreadyExists(locals.fullPath))
        {
            return ZUN_ERROR;
        }
        if (ReplayFile::Open(locals.fullPath) != ZUN_SUCCESS)
        {
            return ZUN_ERROR;
        }
        this->ownedFileHeader =
            (ReplayFileHeader *)ReplayFile::Read(sizeof(ReplayFileHeader));
        locals.compressedData =
            (u8 *)ReplayFile::Read(this->ownedFileHeader->compressedPayloadSize);
        FileSystem::CloseWriteFile();
    }
    else
    {
        this->ownedFileHeader = (ReplayFileHeader *)FileSystem::OpenFile(
            path, &locals.fileSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
        locals.compressedData = (u8 *)this->ownedFileHeader + sizeof(ReplayFileHeader);
    }

    locals.allocationSize = this->ownedFileHeader->decompressedPayloadSize;
    this->ownedInputData = (ReplayInputData *)malloc(locals.allocationSize);
    FileSystem::Decrypt(locals.compressedData, this->ownedFileHeader->compressedPayloadSize,
                        REPLAY_PAYLOAD_OUTER_XOR_INITIAL, REPLAY_PAYLOAD_OUTER_XOR_STEP,
                        REPLAY_PAYLOAD_OUTER_CHUNK_SIZE, this->ownedFileHeader->compressedPayloadSize);
    FileSystem::Decrypt(locals.compressedData, this->ownedFileHeader->compressedPayloadSize,
                        REPLAY_PAYLOAD_INNER_XOR_INITIAL, REPLAY_PAYLOAD_INNER_XOR_STEP,
                        REPLAY_PAYLOAD_INNER_CHUNK_SIZE, this->ownedFileHeader->compressedPayloadSize);
    DecompressData(locals.compressedData, this->ownedFileHeader->compressedPayloadSize,
                       (u8 *)this->ownedInputData,
                       this->ownedFileHeader->decompressedPayloadSize);

    locals.inputData = this->ownedInputData;
    this->fpsStreamBase =
        (locals.inputData->inputStreamSize + sizeof(ReplayInputData)) +
        reinterpret_cast<u8 *>(this->ownedInputData);
    if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
    {
        free(locals.compressedData);
    }
    return ZUN_SUCCESS;
}

ZunResult ReplayManager::WriteReplay(char *path, char *replayName)
{
    i32 userDataAllocationSize;
    ReplayWriteLocals locals;

    locals.inputData = this->ownedInputData;
    strcpy(locals.inputData->replayName, replayName);
    for (locals.i = strlen(replayName);
         locals.i < static_cast<i32>(sizeof(locals.inputData->replayName) - 1);
         locals.i++)
    {
        locals.inputData->replayName[locals.i] = ' ';
    }

    locals.inputData->inputStreamSize =
        reinterpret_cast<u8 *>(this->inputCursor) -
        reinterpret_cast<u8 *>(locals.inputData + 1);
    locals.inputData->fpsStreamSize = this->fpsCursor - this->fpsStreamBase;
    locals.inputData->slowRate =
        100.0f - (f32)(g_Supervisor.lagNumerator / g_Supervisor.lagDenominator) * 100.0f;

    _mkdir("replay");
    sprintf(locals.fullPath, "replay/%s", path);

    locals.totalStreamSize =
        sizeof(ReplayInputData) + locals.inputData->inputStreamSize +
        locals.inputData->fpsStreamSize;
    locals.uncompressedData = (u8 *)malloc(locals.totalStreamSize);
    memcpy(locals.uncompressedData, this->ownedInputData,
           sizeof(ReplayInputData) + locals.inputData->inputStreamSize);
    memcpy(locals.uncompressedData + sizeof(ReplayInputData) +
               locals.inputData->inputStreamSize,
           this->fpsStreamBase, locals.inputData->fpsStreamSize);

    locals.compressedData = CompressData(
        locals.uncompressedData,
        sizeof(ReplayInputData) + locals.inputData->inputStreamSize +
            locals.inputData->fpsStreamSize,
        &locals.compressedSize);
    free(locals.uncompressedData);

    FileSystem::Encrypt(locals.compressedData, locals.compressedSize,
                        REPLAY_PAYLOAD_INNER_XOR_INITIAL, REPLAY_PAYLOAD_INNER_XOR_STEP,
                        REPLAY_PAYLOAD_INNER_CHUNK_SIZE, locals.compressedSize);
    FileSystem::Encrypt(locals.compressedData, locals.compressedSize,
                        REPLAY_PAYLOAD_OUTER_XOR_INITIAL, REPLAY_PAYLOAD_OUTER_XOR_STEP,
                        REPLAY_PAYLOAD_OUTER_CHUNK_SIZE, locals.compressedSize);

    this->ownedFileHeader->decompressedPayloadSize =
        sizeof(ReplayInputData) + locals.inputData->inputStreamSize +
        locals.inputData->fpsStreamSize;
    this->ownedFileHeader->compressedPayloadSize = locals.compressedSize;
    this->ownedFileHeader->userDataOffset =
        this->ownedFileHeader->compressedPayloadSize + sizeof(ReplayFileHeader);

    FileSystem::OpenWriteFile(locals.fullPath);
    FileSystem::WriteToOpenFile(this->ownedFileHeader, sizeof(ReplayFileHeader));
    FileSystem::WriteToOpenFile(locals.compressedData, locals.compressedSize);
    free(locals.compressedData);

    userDataAllocationSize = 0xffff;
    locals.userData = (u8 *)malloc(userDataAllocationSize);
    memset(locals.userData, 0, 0xffff);
    locals.userDataHeader = (ReplayUserDataHeader *)locals.userData;
    locals.userDataHeader->magic = REPLAY_USER_DATA_MAGIC;
    locals.userDataHeader->kind = REPLAY_USER_DATA_SUMMARY;
    locals.userDataCursor = (char *)(locals.userDataHeader + 1);
    locals.userDataCursor += sprintf(
        locals.userDataCursor,
        "\x93\x8c\x95\xfb\x95\xb6\x89\xd4\x92\x9f\x20\x83\x8a\x83\x76"
        "\x83\x8c\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8b\x8f\xee"
        "\x95\xf1\r\n");
    locals.userDataCursor +=
        sprintf(locals.userDataCursor, "Version %s\r\n", "1.02a");
    locals.userDataCursor += sprintf(locals.userDataCursor, "Name %s\r\n",
                                     locals.inputData->replayName);
    if (locals.inputData->sceneGroup == SCENE_EXTRA_GROUP)
    {
        locals.userDataCursor +=
            sprintf(locals.userDataCursor, "Level EX\r\n");
    }
    else
    {
        locals.userDataCursor += sprintf(locals.userDataCursor,
                                         "Level %d\r\n",
                                         locals.inputData->sceneGroup + 1);
    }
    locals.userDataCursor += sprintf(locals.userDataCursor, "Scene %d\r\n",
                                     locals.inputData->sceneIndex + 1);
    locals.localTime = LocalTimeFromStoredTimestamp(&locals.inputData->timestamp);
    locals.userDataCursor += sprintf(
        locals.userDataCursor, "Date %.2d/%.2d/%.2d %.2d:%.2d\r\n",
        locals.localTime->tm_year % 100, locals.localTime->tm_mon + 1,
        locals.localTime->tm_mday, locals.localTime->tm_hour,
        locals.localTime->tm_min);
    locals.userDataCursor += sprintf(locals.userDataCursor, "Score %d\r\n",
                                     locals.inputData->score);
    locals.userDataCursor +=
        sprintf(locals.userDataCursor, "Slow Rate %2.2f\r\n",
                locals.inputData->slowRate);
    locals.userDataCursor++;
    if ((locals.userDataCursor - (char *)locals.userData) % 4 != 0)
    {
        locals.userDataCursor +=
            4 - (locals.userDataCursor - (char *)locals.userData) % 4;
    }
    locals.userDataHeader->chunkSize =
        locals.userDataCursor - (char *)locals.userData;
    FileSystem::WriteToOpenFile(locals.userData,
                      locals.userDataCursor - (char *)locals.userData);

    memset(locals.userData, 0, 0xffff);
    locals.userDataHeader = (ReplayUserDataHeader *)locals.userData;
    locals.userDataHeader->magic = REPLAY_USER_DATA_MAGIC;
    locals.userDataHeader->kind = REPLAY_USER_DATA_COMMENT;
    locals.userDataCursor = (char *)(locals.userDataHeader + 1);
    locals.userDataCursor += sprintf(
        locals.userDataCursor,
        "\x83\x52\x83\x81\x83\x93\x83\x67\x82\xf0\x8f\x91\x82\xaf"
        "\x82\xdc\x82\xb7");
    locals.userDataCursor++;
    if ((locals.userDataCursor - (char *)locals.userData) % 4 != 0)
    {
        locals.userDataCursor +=
            4 - (locals.userDataCursor - (char *)locals.userData) % 4;
    }
    locals.userDataHeader->chunkSize =
        locals.userDataCursor - (char *)locals.userData;
    FileSystem::WriteToOpenFile(locals.userData,
                      locals.userDataCursor - (char *)locals.userData);
    free(locals.userData);
    FileSystem::CloseWriteFile();
    return ZUN_SUCCESS;
}

ReplayManager::~ReplayManager()
{
    struct FreeSlots
    {
        void *fileHeader;
        void *recordOwnedFpsData;
        void *ownedInputData;
    } freeSlots;

    utils::DebugPrint("shitdown ReplayInf\n");
    if (this->ownedInputData != NULL)
    {
        freeSlots.ownedInputData = this->ownedInputData;
        free(freeSlots.ownedInputData);
    }
    if (this->mode == REPLAY_MANAGER_RECORD && this->fpsStreamBase != NULL)
    {
        freeSlots.recordOwnedFpsData = this->fpsStreamBase;
        free(freeSlots.recordOwnedFpsData);
    }
    if (this->ownedFileHeader != NULL)
    {
        freeSlots.fileHeader = this->ownedFileHeader;
        free(freeSlots.fileHeader);
    }
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    if (this == g_ReplayManager)
    {
        g_ReplayManager = NULL;
    }
}

ReplayManager *ReplayManager::Create(i32 mode, char *path)
{
    ChainElem *elem;
    ReplayManager *replayManager;

    replayManager = new ReplayManager();
    if (replayManager->Initialize(mode, path) != ZUN_SUCCESS)
    {
        goto failure;
    }

    elem = g_Chain.CreateElem(ReplayManager::OnUpdate);
    elem->arg = replayManager;
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_REPLAY);
    replayManager->calcChain = elem;

    elem = g_Chain.CreateElem(ReplayManager::OnDraw);
    elem->arg = replayManager;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_REPLAY);
    replayManager->drawChain = elem;
    return replayManager;

failure:
    if (replayManager != NULL)
    {
        delete replayManager;
        replayManager = NULL;
    }
    return NULL;
}

ReplayManager *ReplayManager::Load(char *path)
{
    ReplayManager *replayManager;

    replayManager = new ReplayManager();
    if (replayManager->Initialize(REPLAY_MANAGER_LOAD_ONLY, path) != ZUN_SUCCESS)
    {
        delete replayManager;
        replayManager = NULL;
        return NULL;
    }
    return replayManager;
}

void ReplayManager::Destroy(ReplayManager *replayManager)
{
    ReplayManager *manager = replayManager;

    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
    }
}

ChainCallbackResult ReplayManager::DrawFps()
{
    Float3 position;

    if (this->mode == REPLAY_MANAGER_PLAYBACK)
    {
        g_AsciiManager.SetColor(
            (f32)this->replayFps < REPLAY_FPS_DISPLAY_LOW_CUTOFF
                ? REPLAY_FPS_DISPLAY_LOW_COLOR
                : ((f32)this->replayFps < REPLAY_FPS_DISPLAY_NORMAL_CUTOFF
                       ? REPLAY_FPS_DISPLAY_MID_COLOR
                       : COLOR_WHITE));
        position.x = 485.0f;
        position.y = 452.0f;
        position.z = 0.0f;
        g_AsciiManager.AddFormatText(&position, "%3d", this->replayFps);
        g_AsciiManager.SetColor(COLOR_WHITE);
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

struct ReplayFrameScratch
{
    u32 unused[2];

    ReplayFrameScratch()
    {
    }
};

ChainCallbackResult ReplayManager::ProcessFrame()
{
    ReplayFrameScratch conversionScratch;

    if (this->mode == REPLAY_MANAGER_RECORD)
    {
        g_ControllerInputSlots[0].replayHistory.previous =
            g_ControllerInputSlots[0].replayHistory.current;
        g_ControllerInputSlots[0].replayHistory.current = g_ControllerInputSlots[0].current;
        g_ControllerInputSlots[0].UpdateReplayHistory();
        g_ControllerInputSlots[0].replayHistory.pressed = g_ControllerInputSlots[0].pressed;

        if ((u32)(reinterpret_cast<u8 *>(this->inputCursor) -
                  reinterpret_cast<u8 *>(this->ownedInputData)) >=
            REPLAY_RECORDING_INPUT_ALLOCATION_SIZE)
        {
            utils::DebugPrint("error : replay byffer over\n");
            return CHAIN_CALLBACK_RESULT_CONTINUE;
        }

        this->inputCursor->currentInput =
            g_ControllerInputSlots[0].replayHistory.current;
        this->inputCursor->pressedInput =
            g_ControllerInputSlots[0].replayHistory.pressed;
        this->inputCursor->releasedInput =
            g_ControllerInputSlots[0].replayHistory.released;

        if (this->frameCounter % REPLAY_FPS_SAMPLE_INTERVAL == 0)
        {
            // Round by adding 0.5 before truncation; saturate the upper end.
            *this->fpsCursor = REPLAY_FPS_SAMPLE_MAX + 1 <= g_Supervisor.currentFps + 0.5f
                                   ? REPLAY_FPS_SAMPLE_MAX
                                   : (u8)(g_Supervisor.currentFps + 0.5f);
            this->fpsCursor++;
        }
    }
    else
    {
        g_ControllerInputSlots[0].replayHistory.previous =
            g_ControllerInputSlots[0].replayHistory.current;
        g_ControllerInputSlots[0].replayHistory.current =
            this->inputCursor->currentInput;
        g_ControllerInputSlots[0].replayHistory.pressed =
            this->inputCursor->pressedInput;
        g_ControllerInputSlots[0].replayHistory.released =
            this->inputCursor->releasedInput;

        if (this->frameCounter % REPLAY_FPS_SAMPLE_INTERVAL == 0)
        {
            this->replayFps = *this->fpsCursor;
            this->fpsCursor++;
        }
    }

    ++this->inputCursor;
    this->frameCounter++;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult __fastcall ReplayManager::OnUpdate(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<ReplayManager *>(argument)->ProcessFrame();
}

ChainCallbackResult __fastcall ReplayManager::OnDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<ReplayManager *>(argument)->DrawFps();
}

} // namespace th095
