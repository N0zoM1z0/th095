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

enum
{
    REPLAY_USER_DATA_BUFFER_SIZE = 0xffff,
    // Each user data chunk is padded to a multiple of this.
    REPLAY_USER_DATA_ALIGNMENT = 4,
};

#define REPLAY_FPS_DISPLAY_X 485.0f
#define REPLAY_FPS_DISPLAY_Y 452.0f

static const D3DCOLOR REPLAY_FPS_DISPLAY_LOW_COLOR = 0xff5050ff;
static const D3DCOLOR REPLAY_FPS_DISPLAY_MID_COLOR = 0xffa0a0ff;

ReplayManager::ReplayManager()
{
    utils::DebugPrint("initialize ReplayInf\n");
    memset(this, 0, sizeof(ReplayManager));
}

ZunResult ReplayManager::Initialize(i32 mode, char *path)
{
    u32 fpsSize;
    u32 streamSize;
    u32 headerBytes;

    this->mode = static_cast<ReplayManagerMode>(mode);
    if (this->mode == REPLAY_MANAGER_RECORD)
    {
        g_ReplayManager = this;
        headerBytes = sizeof(ReplayFileHeader);
        this->ownedFileHeader = (ReplayFileHeader *)malloc(headerBytes);
        streamSize = REPLAY_RECORDING_INPUT_ALLOCATION_SIZE;
        this->ownedInputData = (ReplayInputData *)malloc(streamSize);
        fpsSize = REPLAY_RECORDING_FPS_ALLOCATION_SIZE;
        this->fpsStreamBase = (u8 *)malloc(fpsSize);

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
        g_Rng.SetSeed(this->activeInputData->rngSeed);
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
    u32 bufferSize;
    i32 loadedSize;
    char name[0x100];
    ReplayInputData *inputData;
    u8 *compressedData;

    compressedData = NULL;
    strcpy(this->path, path);

    if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
    {
        sprintf(name, "replay/%s", path);
        if (!FileSystem::CheckIfFileAlreadyExists(name))
        {
            return ZUN_ERROR;
        }
        if (ReplayFile::Open(name) != ZUN_SUCCESS)
        {
            return ZUN_ERROR;
        }
        this->ownedFileHeader =
            (ReplayFileHeader *)ReplayFile::Read(sizeof(ReplayFileHeader));
        compressedData =
            (u8 *)ReplayFile::Read(this->ownedFileHeader->compressedPayloadSize);
        FileSystem::CloseWriteFile();
    }
    else
    {
        this->ownedFileHeader = (ReplayFileHeader *)FileSystem::OpenFile(
            path, &loadedSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
        compressedData = (u8 *)this->ownedFileHeader + sizeof(ReplayFileHeader);
    }

    bufferSize = this->ownedFileHeader->decompressedPayloadSize;
    this->ownedInputData = (ReplayInputData *)malloc(bufferSize);
    FileSystem::Decrypt(compressedData, this->ownedFileHeader->compressedPayloadSize,
                        REPLAY_PAYLOAD_OUTER_XOR_INITIAL, REPLAY_PAYLOAD_OUTER_XOR_STEP,
                        REPLAY_PAYLOAD_OUTER_CHUNK_SIZE, this->ownedFileHeader->compressedPayloadSize);
    FileSystem::Decrypt(compressedData, this->ownedFileHeader->compressedPayloadSize,
                        REPLAY_PAYLOAD_INNER_XOR_INITIAL, REPLAY_PAYLOAD_INNER_XOR_STEP,
                        REPLAY_PAYLOAD_INNER_CHUNK_SIZE, this->ownedFileHeader->compressedPayloadSize);
    DecompressData(compressedData, this->ownedFileHeader->compressedPayloadSize,
                       (u8 *)this->ownedInputData,
                       this->ownedFileHeader->decompressedPayloadSize);

    inputData = this->ownedInputData;
    this->fpsStreamBase =
        (inputData->inputStreamSize + sizeof(ReplayInputData)) +
        reinterpret_cast<u8 *>(this->ownedInputData);
    if (g_ReplayUsesArchive == REPLAY_PLAYBACK_SOURCE_LOOSE_FILE)
    {
        free(compressedData);
    }
    return ZUN_SUCCESS;
}

ZunResult ReplayManager::WriteReplay(char *path, char *replayName)
{
    i32 userSize;
    i32 byteCount;
    tm *date;
    ReplayUserDataHeader *head;
    u8 *userData;
    char *infoEnd;
    i32 k;
    char name[0x100];
    ReplayInputData *inputData;
    i32 written;
    u8 *uncompressedData;
    u8 *compressed;

    inputData = this->ownedInputData;
    strcpy(inputData->replayName, replayName);
    for (k = strlen(replayName);
         k < static_cast<i32>(sizeof(inputData->replayName) - 1);
         k++)
    {
        inputData->replayName[k] = ' ';
    }

    inputData->inputStreamSize =
        reinterpret_cast<u8 *>(this->inputCursor) -
        reinterpret_cast<u8 *>(inputData + 1);
    inputData->fpsStreamSize = this->fpsCursor - this->fpsStreamBase;
    inputData->slowRate =
        100.0f - (f32)(g_Supervisor.lagNumerator / g_Supervisor.lagDenominator) * 100.0f;

    _mkdir("replay");
    sprintf(name, "replay/%s", path);

    byteCount =
        sizeof(ReplayInputData) + inputData->inputStreamSize +
        inputData->fpsStreamSize;
    uncompressedData = (u8 *)malloc(byteCount);
    memcpy(uncompressedData, this->ownedInputData,
           sizeof(ReplayInputData) + inputData->inputStreamSize);
    memcpy(uncompressedData + sizeof(ReplayInputData) +
               inputData->inputStreamSize,
           this->fpsStreamBase, inputData->fpsStreamSize);

    compressed = CompressData(
        uncompressedData,
        sizeof(ReplayInputData) + inputData->inputStreamSize +
            inputData->fpsStreamSize,
        &written);
    free(uncompressedData);

    FileSystem::Encrypt(compressed, written,
                        REPLAY_PAYLOAD_INNER_XOR_INITIAL, REPLAY_PAYLOAD_INNER_XOR_STEP,
                        REPLAY_PAYLOAD_INNER_CHUNK_SIZE, written);
    FileSystem::Encrypt(compressed, written,
                        REPLAY_PAYLOAD_OUTER_XOR_INITIAL, REPLAY_PAYLOAD_OUTER_XOR_STEP,
                        REPLAY_PAYLOAD_OUTER_CHUNK_SIZE, written);

    this->ownedFileHeader->decompressedPayloadSize =
        sizeof(ReplayInputData) + inputData->inputStreamSize +
        inputData->fpsStreamSize;
    this->ownedFileHeader->compressedPayloadSize = written;
    this->ownedFileHeader->userDataOffset =
        this->ownedFileHeader->compressedPayloadSize + sizeof(ReplayFileHeader);

    FileSystem::OpenWriteFile(name);
    FileSystem::WriteToOpenFile(this->ownedFileHeader, sizeof(ReplayFileHeader));
    FileSystem::WriteToOpenFile(compressed, written);
    free(compressed);

    userSize = REPLAY_USER_DATA_BUFFER_SIZE;
    userData = (u8 *)malloc(userSize);
    memset(userData, 0, REPLAY_USER_DATA_BUFFER_SIZE);
    head = (ReplayUserDataHeader *)userData;
    head->magic = REPLAY_USER_DATA_MAGIC;
    head->kind = REPLAY_USER_DATA_SUMMARY;
    infoEnd = (char *)(head + 1);
    infoEnd += sprintf(
        infoEnd,
        "\x93\x8c\x95\xfb\x95\xb6\x89\xd4\x92\x9f\x20\x83\x8a\x83\x76"
        "\x83\x8c\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8b\x8f\xee"
        "\x95\xf1\r\n");
    infoEnd +=
        sprintf(infoEnd, "Version %s\r\n", "1.02a");
    infoEnd += sprintf(infoEnd, "Name %s\r\n",
                                     inputData->replayName);
    if (inputData->sceneGroup == SCENE_EXTRA_GROUP)
    {
        infoEnd +=
            sprintf(infoEnd, "Level EX\r\n");
    }
    else
    {
        infoEnd += sprintf(infoEnd,
                                         "Level %d\r\n",
                                         inputData->sceneGroup + 1);
    }
    infoEnd += sprintf(infoEnd, "Scene %d\r\n",
                                     inputData->sceneIndex + 1);
    date = LocalTimeFromStoredTimestamp(&inputData->timestamp);
    infoEnd += sprintf(
        infoEnd, "Date %.2d/%.2d/%.2d %.2d:%.2d\r\n",
        date->tm_year % 100, date->tm_mon + 1,
        date->tm_mday, date->tm_hour,
        date->tm_min);
    infoEnd += sprintf(infoEnd, "Score %d\r\n",
                                     inputData->score);
    infoEnd +=
        sprintf(infoEnd, "Slow Rate %2.2f\r\n",
                inputData->slowRate);
    infoEnd++;
    if ((infoEnd - (char *)userData) % REPLAY_USER_DATA_ALIGNMENT != 0)
    {
        infoEnd +=
            REPLAY_USER_DATA_ALIGNMENT -
            (infoEnd - (char *)userData) % REPLAY_USER_DATA_ALIGNMENT;
    }
    head->chunkSize =
        infoEnd - (char *)userData;
    FileSystem::WriteToOpenFile(userData,
                      infoEnd - (char *)userData);

    memset(userData, 0, REPLAY_USER_DATA_BUFFER_SIZE);
    head = (ReplayUserDataHeader *)userData;
    head->magic = REPLAY_USER_DATA_MAGIC;
    head->kind = REPLAY_USER_DATA_COMMENT;
    infoEnd = (char *)(head + 1);
    infoEnd += sprintf(
        infoEnd,
        "\x83\x52\x83\x81\x83\x93\x83\x67\x82\xf0\x8f\x91\x82\xaf"
        "\x82\xdc\x82\xb7");
    infoEnd++;
    if ((infoEnd - (char *)userData) % REPLAY_USER_DATA_ALIGNMENT != 0)
    {
        infoEnd +=
            REPLAY_USER_DATA_ALIGNMENT -
            (infoEnd - (char *)userData) % REPLAY_USER_DATA_ALIGNMENT;
    }
    head->chunkSize =
        infoEnd - (char *)userData;
    FileSystem::WriteToOpenFile(userData,
                      infoEnd - (char *)userData);
    free(userData);
    FileSystem::CloseWriteFile();
    return ZUN_SUCCESS;
}

ReplayManager::~ReplayManager()
{
    void *fileHeader;
    void *recordOwnedFpsData;
    void *inputData;

    utils::DebugPrint("shitdown ReplayInf\n");
    if (this->ownedInputData != NULL)
    {
        inputData = this->ownedInputData;
        free(inputData);
    }
    if (this->mode == REPLAY_MANAGER_RECORD && this->fpsStreamBase != NULL)
    {
        recordOwnedFpsData = this->fpsStreamBase;
        free(recordOwnedFpsData);
    }
    if (this->ownedFileHeader != NULL)
    {
        fileHeader = this->ownedFileHeader;
        free(fileHeader);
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
        position.x = REPLAY_FPS_DISPLAY_X;
        position.y = REPLAY_FPS_DISPLAY_Y;
        position.z = 0.0f;
        g_AsciiManager.AddFormatText(&position, "%3d", this->replayFps);
        g_AsciiManager.SetColor(COLOR_WHITE);
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

ChainCallbackResult ReplayManager::ProcessFrame()
{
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
