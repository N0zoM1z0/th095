#include "AnmManager.hpp"
#include "FileOpenSource.hpp"
#include "AnmResourceSlot.hpp"
#include "AnmTextureFormat.hpp"
#include "AnmWireFormat.hpp"
#include "SupervisorLockSlot.hpp"

#include <stdlib.h>

namespace th095
{

// These call sites materialize the array sizes and buffer pointers before
// calling the CRT. The inline parameter homes reproduce that sequence on VC7.1
// without implying an allocator object: the target references only malloc/free.
static inline void *AllocateAnmArray(i32 bytes)
{
    return malloc(bytes);
}

static inline void FreeAnmBuffer(void *buffer)
{
    free(buffer);
}

const D3DFORMAT g_TextureFormatD3D8Mapping[ANM_TEXTURE_FORMAT_COUNT] = {
    D3DFMT_UNKNOWN, D3DFMT_A8R8G8B8, D3DFMT_A1R5G5B5,
    D3DFMT_R5G6B5, D3DFMT_R8G8B8, D3DFMT_A4R4G4B4};
const u32 g_TextureFormatBytesPerPixel[ANM_TEXTURE_FORMAT_COUNT] = {4, 4, 2, 2, 3, 2};

#if !defined(DIFFBUILD) && !defined(TH095_MATCH_EXACT)
// RT-007: LoadAnm and ServicePreloadedAnims can both postload the same
// entry. Serialize the consumers with Supervisor lock 6. PreloadAnm's wait
// must remain outside this lock so the main thread can complete the entry.
static __forceinline void EnterAnmPostloadCriticalSection()
{
    g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_RESOURCE_WORKER);
}

static __forceinline void LeaveAnmPostloadCriticalSection()
{
    g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_RESOURCE_WORKER);
}

// PostloadAnmEntry can return NULL if texture creation fails.
#define ANM_POSTLOAD_PENDING(anm) ((anm) != NULL && (anm)->postloadEntryNumber != 0)
#else
// Retail neither locks the consumers nor rechecks the pointer in this loop.
static __forceinline void EnterAnmPostloadCriticalSection() {}
static __forceinline void LeaveAnmPostloadCriticalSection() {}
#define ANM_POSTLOAD_PENDING(anm) ((anm)->postloadEntryNumber != 0)
#endif
// FUNCTION: TH095 0x00442E10.
i32 AnmManager::CreateTextureFromFile(
    AnmTextureEntry *entry, i32 format, i32 colorKey)
{
    format = GetAnmFormat(format);
    if (D3DXCreateTextureFromFileInMemoryEx(
            g_Supervisor.d3dDevice, entry->rawData, entry->sourceByteCount,
            0, 0, 0, 0,
            g_TextureFormatD3D8Mapping[format], D3DPOOL_MANAGED,
            D3DX_FILTER_LINEAR, D3DX_DEFAULT, colorKey, NULL, NULL,
            &entry->texture) != D3D_OK)
    {
        return ZUN_ERROR;
    }

    this->ApplyTextureAlphaBleed(entry);
    entry->bytesPerPixel = g_TextureFormatBytesPerPixel[format];
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00442E90.
i32 AnmManager::CreateTextureFromAnm(
    AnmTextureEntry *entry, void *textureData, i32 format)
{
    IDirect3DSurface8 *textureSurfaceLevel;
    RECT sourceRect;
    AnmTextureHeader *header;

    textureSurfaceLevel = NULL;
    format = GetAnmFormat(format);
    header = reinterpret_cast<AnmTextureHeader *>(textureData);
    sourceRect.left = 0;
    sourceRect.top = 0;
    sourceRect.right = header->width;
    sourceRect.bottom = header->height;

    if (D3DXCreateTexture(
            g_Supervisor.d3dDevice, header->width, header->height, 1, 0,
            g_TextureFormatD3D8Mapping[format], D3DPOOL_MANAGED,
            &entry->texture) != D3D_OK)
    {
        goto error;
    }

    entry->texture->GetSurfaceLevel(0, &textureSurfaceLevel);
    D3DXLoadSurfaceFromMemory(
        textureSurfaceLevel, NULL, NULL,
        reinterpret_cast<u8 *>(textureData) + sizeof(AnmTextureHeader),
        g_TextureFormatD3D8Mapping[header->format],
        g_TextureFormatBytesPerPixel[header->format] * header->width, NULL,
        &sourceRect, D3DX_FILTER_NONE, 0);
    entry->bytesPerPixel = g_TextureFormatBytesPerPixel[format];

    if (textureSurfaceLevel != NULL)
    {
        textureSurfaceLevel->Release();
        textureSurfaceLevel = NULL;
    }
    return ZUN_SUCCESS;

error:
    if (textureSurfaceLevel != NULL)
    {
        textureSurfaceLevel->Release();
        textureSurfaceLevel = NULL;
    }
    return ZUN_ERROR;
}

// FUNCTION: TH095 0x00442FC0.
i32 AnmManager::CreateEmptyTexture(
    AnmTextureEntry *entry, i32 width, i32 height, i32 format)
{
    D3DXCreateTexture(
        g_Supervisor.d3dDevice, width, height, 1, 0,
        g_TextureFormatD3D8Mapping[format], D3DPOOL_MANAGED, &entry->texture);
    entry->bytesPerPixel = g_TextureFormatBytesPerPixel[format];
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00443010.
AnmLoaded *AnmManager::LoadAnm(i32 anmIdx, const char *filename)
{
    utils::DebugPrint("::loadAnim : %s\n", filename);
    AnmLoaded *anm = this->ReadAnmEntries(anmIdx, filename);
    EnterAnmPostloadCriticalSection();
    if (anm != NULL)
    {
        anm->postloadEntryNumber = 1;
        while (ANM_POSTLOAD_PENDING(anm))
        {
            anm = this->PostloadAnmEntry(anm);
        }
    }
    LeaveAnmPostloadCriticalSection();
    return anm;
}
#undef ANM_POSTLOAD_PENDING

// FUNCTION: TH095 0x00443070.
AnmLoaded *AnmManager::ReadAnmEntries(
    i32 anmIdx, const char *filename)
{
    i32 stopRequested;
    AnmFileEntryV4 *currentEntry;
    i32 scripts;
    i32 loadStatus;
    AnmFileEntryV4 *rawData;
    AnmPreloadSlot *fileSlot;
    i32 entryCount;
    i32 spriteCount;
    i32 i;

    utils::DebugPrint("::preloadAnim : %s\n", filename);
    if (anmIdx >= ANM_RESOURCE_SLOT_COUNT)
    {
        g_GameErrorContext.Fatal(
            "\x83\x65\x83\x4e\x83\x58\x83\x60\x83\x83\x8a\x69\x94\x5b"
            "\x90\xe6\x82\xaa\x91\xab\x82\xe8\x82\xdc\x82\xb9\x82\xf1"
            "\r\n");
        return NULL;
    }

    if (this->slots[anmIdx].loaded.rawData != NULL)
    {
        utils::DebugPrint(":: old delete\n");
        this->slots[anmIdx].releasePending = 1;
        while (this->slots[anmIdx].releasePending != 0 &&
               ReadWorkerSignal(stopRequested,
                    g_Supervisor.replayScanWorker.exitSignal) == 0)
        {
            Sleep(1);
        }
    }

    rawData = reinterpret_cast<AnmFileEntryV4 *>(
        FileSystem::OpenFile(const_cast<char *>(filename), NULL, FileSystem::FILE_OPEN_ARCHIVE_ENTRY));
    entryCount = 0;
    scripts = 0;
    spriteCount = 0;
    i = 0;
    fileSlot = &this->slots[anmIdx];
    if (rawData == NULL)
        return NULL;

    fileSlot->loaded.anmIdx = anmIdx;
    fileSlot->loaded.rawData = rawData;
    strcpy(fileSlot->path, filename);
    currentEntry = rawData;
    while (true)
    {
        entryCount++;
        scripts += currentEntry->numScripts;
        spriteCount += currentEntry->numSprites;
        if (currentEntry->nextOffset == 0)
            break;
        currentEntry = reinterpret_cast<AnmFileEntryV4 *>(
            reinterpret_cast<u8 *>(currentEntry) +
            currentEntry->nextOffset);
    }

    fileSlot->loaded.totalEntries = entryCount;
    fileSlot->loaded.textures = reinterpret_cast<AnmTextureEntry *>(
        malloc(entryCount * sizeof(AnmTextureEntry)));
    memset(fileSlot->loaded.textures, 0,
           entryCount * sizeof(AnmTextureEntry));
    fileSlot->loaded.sprites = reinterpret_cast<AnmLoadedSprite *>(
        AllocateAnmArray(spriteCount * sizeof(AnmLoadedSprite)));
    fileSlot->loaded.scripts = reinterpret_cast<AnmRawInstr **>(
        AllocateAnmArray(scripts * sizeof(AnmRawInstr *)));

    currentEntry = rawData;
    entryCount = 0;
    spriteCount = 0;
    scripts = 0;
    while (true)
    {
        loadStatus = this->LoadExternalTextureData(
            &fileSlot->loaded, i, &spriteCount,
            &scripts, currentEntry);
        if (loadStatus < ZUN_SUCCESS)
            return NULL;

        i++;
        if (currentEntry->nextOffset == 0)
            break;
        currentEntry = reinterpret_cast<AnmFileEntryV4 *>(
            reinterpret_cast<u8 *>(currentEntry) +
            currentEntry->nextOffset);
    }
    return &fileSlot->loaded;
}

// FUNCTION: TH095 0x004432E0.
AnmLoaded *AnmManager::PreloadAnm(
    i32 anmIdx, const char *filename)
{
    i32 finalStop;
    i32 stopRequested;
    AnmLoaded *anm;

    if (this->slots[anmIdx].loaded.rawData != NULL)
    {
        utils::DebugPrint("::preloadAnim already : %s\n", filename);
        return &this->slots[anmIdx].loaded;
    }

    anm = this->ReadAnmEntries(anmIdx, filename);
    if (anm == NULL)
        return NULL;

    anm->postloadEntryNumber = 1;
    while (anm->postloadEntryNumber != 0 &&
           ReadWorkerSignal(stopRequested,
                    g_Supervisor.replayScanWorker.exitSignal) == 0)
    {
        Sleep(1);
    }
    utils::DebugPrint("::preloadAnimEnd : %s\n", filename);
    ReadWorkerSignal(finalStop, g_Supervisor.replayScanWorker.exitSignal);
    return finalStop ? NULL : anm;
}

enum
{
    ANM_ENTRY_VERSION = 4,
    ANM_EMPTY_TEXTURE_PREFIX = '@'
};

// The script directory follows the single-word sprite offsets. Each
// instruction stream is addressed relative to this entry's header.
struct AnmV4ScriptDirectoryEntry
{
    u32 unconsumedWord;
    u32 instructionOffset;
};
typedef char AnmV4ScriptDirectoryEntryLayout[
    (sizeof(AnmV4ScriptDirectoryEntry) == 8 &&
     offsetof(AnmV4ScriptDirectoryEntry, instructionOffset) == 4) ? 1 : -1];

// FUNCTION: TH095 0x004433A0.
i32 AnmManager::LoadExternalTextureData(
    AnmLoaded *anm, i32 entryNumber, i32 *, i32 *,
    AnmFileEntryV4 *rawEntry)
{
    u8 *data;
    i32 byteCount;
    const char *entryName;
    AnmFileEntryV4 *startOfEntry;
    i32 ret;

    ret = 0;
    if (rawEntry == NULL)
    {
        g_GameErrorContext.Fatal(
            "\x83\x41\x83\x6a\x83\x81\x82\xaa\x93\xc7\x82\xdd\x8d\x9e"
            "\x82\xdf\x82\xdc\x82\xb9\x82\xf1\x81\x42\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x8e\xb8\x82\xed\x82\xea\x82\xc4\x82\xe9"
            "\x82\xa9\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }

    startOfEntry = rawEntry;
    if (startOfEntry->version != ANM_ENTRY_VERSION)
    {
        g_GameErrorContext.Fatal(
            "\x83\x41\x83\x6a\x83\x81\x82\xcc\x83\x6f\x81\x5b\x83\x57"
            "\x83\x87\x83\x93\x82\xaa\x88\xe1\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }

    if (!startOfEntry->hasData)
    {
        entryName = reinterpret_cast<const char *>(
            reinterpret_cast<u8 *>(startOfEntry) +
            startOfEntry->nameOffset);
        if (entryName[0] != ANM_EMPTY_TEXTURE_PREFIX)
        {
            data = FileSystem::OpenFile(
                const_cast<char *>(entryName), &byteCount, FileSystem::FILE_OPEN_DISK_PATH);
            if (data == NULL)
            {
                g_GameErrorContext.Fatal(
                    "\x83\x65\x83\x4e\x83\x58\x83\x60\x83\x83 %s "
                    "\x82\xaa\x93\xc7\x82\xdd\x8d\x9e\x82\xdf\x82\xdc"
                    "\x82\xb9\x82\xf1\x81\x42\x83\x66\x81\x5b\x83\x5e"
                    "\x82\xaa\x8e\xb8\x82\xed\x82\xea\x82\xc4\x82\xe9"
                    "\x82\xa9\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc"
                    "\x82\xb7\r\n",
                    entryName);
                return ZUN_ERROR;
            }
            anm->textures[entryNumber].sourceByteCount =
                byteCount;
            anm->textures[entryNumber].rawData =
                data;
        }
    }

    return ret + 1;
}

// FUNCTION: TH095 0x004435A0.
i32 AnmManager::LoadTextureData(
    AnmLoaded *anm, i32 entryNumber, i32 currentSpriteNumber,
    i32 currentScriptNumber, AnmFileEntryV4 *rawEntry)
{
    AnmLoadedSprite loadedSprite;
    const u8 *directory;
    i32 k;
    const AnmRawSprite *rawSprite;
    const char *name;
    D3DSURFACE_DESC surfaceInfo;
    AnmFileEntryV4 *entryStart;
    i32 rc;

    rc = 0;

    if (rawEntry == NULL)
    {
        g_GameErrorContext.Fatal(
            "\x83\x41\x83\x6a\x83\x81\x82\xaa\x93\xc7\x82\xdd\x8d\x9e"
            "\x82\xdf\x82\xdc\x82\xb9\x82\xf1\x81\x42\x83\x66\x81\x5b"
            "\x83\x5e\x82\xaa\x8e\xb8\x82\xed\x82\xea\x82\xc4\x82\xe9"
            "\x82\xa9\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }

    entryStart = rawEntry;
    if (entryStart->version != ANM_ENTRY_VERSION)
    {
        g_GameErrorContext.Fatal(
            "\x83\x41\x83\x6a\x83\x81\x82\xcc\x83\x6f\x81\x5b\x83\x57"
            "\x83\x87\x83\x93\x82\xaa\x88\xe1\x82\xa2\x82\xdc\x82\xb7"
            "\r\n");
        return ZUN_ERROR;
    }

    if (!entryStart->hasData)
    {
        name = reinterpret_cast<const char *>(
            reinterpret_cast<u8 *>(entryStart) + entryStart->nameOffset);

        if (name[0] == ANM_EMPTY_TEXTURE_PREFIX)
        {
            this->CreateEmptyTexture(
                &anm->textures[entryNumber],
                entryStart->width, entryStart->height,
                entryStart->format);
        }
        else if (this->CreateTextureFromFile(
                     &anm->textures[entryNumber],
                     entryStart->format,
                     entryStart->colorKey) != ZUN_SUCCESS)
        {
            g_GameErrorContext.Fatal(
                "\x83\x65\x83\x4e\x83\x58\x83\x60\x83\x83 %s \x82\xaa"
                "\x8d\xec\x90\xac\x82\xc5\x82\xab\x82\xdc\x82\xb9\x82\xf1"
                "\x81\x42\x83\x66\x81\x5b\x83\x5e\x82\xaa\x8e\xb8\x82\xed"
                "\x82\xea\x82\xc4\x82\xe9\x82\xa9\x89\xf3\x82\xea\x82\xc4"
                "\x82\xa2\x82\xdc\x82\xb7\r\n",
                name);
            return ZUN_ERROR;
        }
    }
    else if (this->CreateTextureFromAnm(
                 &anm->textures[entryNumber],
                 reinterpret_cast<u8 *>(entryStart) +
                     entryStart->textureOffset,
                 entryStart->format) != ZUN_SUCCESS)
    {
        g_GameErrorContext.Fatal(
            "\x83\x65\x83\x4e\x83\x58\x83\x60\x83\x83\x82\xaa\x93\xc7"
            "\x82\xdd\x8d\x9e\x82\xdf\x82\xdc\x82\xb9\x82\xf1\x81\x42"
            "\x83\x66\x81\x5b\x83\x5e\x82\xaa\x8e\xb8\x82\xed\x82\xea"
            "\x82\xc4\x82\xe9\x82\xa9\x89\xf3\x82\xea\x82\xc4\x82\xa2"
            "\x82\xdc\x82\xb7\r\n");
        return ZUN_ERROR;
    }

    anm->textures[entryNumber].texture->SetPriority(
        entryStart->priority);
    anm->textures[entryNumber].texture->PreLoad();
    anm->textures[entryNumber].texture->GetLevelDesc(
        0, &surfaceInfo);

    directory = reinterpret_cast<const u8 *>(entryStart) + sizeof(AnmFileEntryV4);
    for (k = 0; k < entryStart->numSprites;
         k++, directory += sizeof(u32))
    {
        rawSprite = reinterpret_cast<const AnmRawSprite *>(
            reinterpret_cast<const u8 *>(entryStart) +
            *reinterpret_cast<const u32 *>(directory));

        loadedSprite.anmIdx = anm->anmIdx;
        loadedSprite.texture =
            anm->textures[entryNumber].texture;
        loadedSprite.scaleFactor.x =
            surfaceInfo.Width / (f32)entryStart->width;
        loadedSprite.scaleFactor.y =
            surfaceInfo.Height / (f32)entryStart->height;
        loadedSprite.startPixelInclusive.x =
            rawSprite->x * loadedSprite.scaleFactor.x;
        loadedSprite.startPixelInclusive.y =
            rawSprite->y * loadedSprite.scaleFactor.y;
        loadedSprite.endPixelInclusive.x =
            (rawSprite->x + rawSprite->width) *
            loadedSprite.scaleFactor.x;
        loadedSprite.endPixelInclusive.y =
            (rawSprite->y + rawSprite->height) *
            loadedSprite.scaleFactor.y;
        loadedSprite.width = surfaceInfo.Width;
        loadedSprite.height = surfaceInfo.Height;

        anm->LoadSprite(currentSpriteNumber, &loadedSprite);
        currentSpriteNumber++;
    }

    for (k = 0; k < entryStart->numScripts;
         k++, directory += sizeof(AnmV4ScriptDirectoryEntry))
    {
        anm->scripts[currentScriptNumber] = reinterpret_cast<AnmRawInstr *>(
            reinterpret_cast<u8 *>(entryStart) +
            reinterpret_cast<const AnmV4ScriptDirectoryEntry *>(directory)->instructionOffset);
        currentScriptNumber++;
    }

    return rc + 1;
}

// FUNCTION: TH095 0x00443480.
AnmLoaded *AnmManager::PostloadAnmEntry(AnmLoaded *anm)
{
    AnmFileEntryV4 *entry;
    i32 numScripts;
    i32 result;
    AnmFileEntryV4 *data;
    i32 entryLoadNumber;
    i32 numSprites;
    i32 currentEntryNumber;

    utils::DebugPrint("::postloadAnim : %d, %d\n", anm->anmIdx,
                      anm->postloadEntryNumber);

    data = reinterpret_cast<AnmFileEntryV4 *>(anm->rawData);
    entryLoadNumber = 0;
    numScripts = 0;
    numSprites = 0;
    currentEntryNumber = 0;
    anm->rawData = data;
    entry = data;

    while (true)
    {
        if (entryLoadNumber == anm->postloadEntryNumber - 1 &&
            (result = this->LoadTextureData(
                 anm, currentEntryNumber, numSprites,
                 numScripts, entry)) < 0)
        {
            anm->postloadEntryNumber = 0;
            return NULL;
        }

        numSprites += entry->numSprites;
        numScripts += entry->numScripts;
        currentEntryNumber++;
        if (entry->nextOffset == 0)
            break;

        entry = reinterpret_cast<AnmFileEntryV4 *>(
            reinterpret_cast<u8 *>(entry) + entry->nextOffset);
        entryLoadNumber++;
        if (entryLoadNumber == anm->postloadEntryNumber)
        {
            anm->postloadEntryNumber++;
            return anm;
        }
    }

    anm->postloadEntryNumber = 0;
    return anm;
}

typedef char AnmResourceSlotCountMatchesStorage[
    (sizeof(((AnmManager *)0)->slots) / sizeof(AnmPreloadSlot) == ANM_RESOURCE_SLOT_COUNT) ? 1 : -1];

// FUNCTION: TH095 0x004438E0.
ZunResult AnmManager::ServicePreloadedAnims()
{
    u32 i;

    EnterAnmPostloadCriticalSection();
    for (i = 0; i < ANM_RESOURCE_SLOT_COUNT; i++)
    {
        if (this->slots[i].releasePending != 0)
        {
            this->ReleaseAnm(i);
            this->slots[i].releasePending = 0;
        }
        else if (this->slots[i].loaded.postloadEntryNumber != 0 &&
                 this->PostloadAnmEntry(&this->slots[i].loaded) == NULL)
        {
            LeaveAnmPostloadCriticalSection();
            return ZUN_ERROR;
        }
    }

    LeaveAnmPostloadCriticalSection();
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00443980.
void AnmManager::ReleaseAnm(i32 anmIdx)
{
    i32 i;

    if (anmIdx < 0 || anmIdx >= sizeof(this->slots) / sizeof(this->slots[0]))
        return;

    if (this->slots[anmIdx].loaded.rawData != NULL)
    {
        this->MarkVmsForDeletion(&this->slots[anmIdx].loaded);
        for (i = 0; i < this->slots[anmIdx].loaded.totalEntries; i++)
        {
            this->ReleaseAnmEntry(&this->slots[anmIdx].loaded.textures[i]);
        }

        FreeAnmBuffer(this->slots[anmIdx].loaded.textures);
        FreeAnmBuffer(this->slots[anmIdx].loaded.sprites);
        FreeAnmBuffer(this->slots[anmIdx].loaded.scripts);
        FreeAnmBuffer(this->slots[anmIdx].loaded.rawData);
        memset(&this->slots[anmIdx], 0, sizeof(AnmPreloadSlot));
    }
}

// FUNCTION: TH095 0x00443AC0.
void AnmManager::ReleaseAnmEntry(AnmTextureEntry *entry)
{
    if (entry->texture != NULL)
    {
        entry->texture->Release();
        entry->texture = NULL;
    }
    if (entry->rawData != NULL)
    {
        FreeAnmBuffer(entry->rawData);
    }
}

// FUNCTION: TH095 0x00443B10.
void AnmLoaded::LoadSprite(i32 spriteIdx, AnmLoadedSprite *loadedSprite)
{
    this->sprites[spriteIdx] = *loadedSprite;

    this->sprites[spriteIdx].uvStart.x =
        this->sprites[spriteIdx].startPixelInclusive.x /
        (this->sprites[spriteIdx].width);
    this->sprites[spriteIdx].uvEnd.x =
        this->sprites[spriteIdx].endPixelInclusive.x /
        (this->sprites[spriteIdx].width);
    this->sprites[spriteIdx].uvStart.y =
        this->sprites[spriteIdx].startPixelInclusive.y /
        (this->sprites[spriteIdx].height);
    this->sprites[spriteIdx].uvEnd.y =
        this->sprites[spriteIdx].endPixelInclusive.y /
        (this->sprites[spriteIdx].height);
    this->sprites[spriteIdx].widthPx =
        (this->sprites[spriteIdx].endPixelInclusive.x -
         this->sprites[spriteIdx].startPixelInclusive.x) /
        loadedSprite->scaleFactor.x;
    this->sprites[spriteIdx].heightPx =
        (this->sprites[spriteIdx].endPixelInclusive.y -
         this->sprites[spriteIdx].startPixelInclusive.y) /
        loadedSprite->scaleFactor.y;
}

} // namespace th095
