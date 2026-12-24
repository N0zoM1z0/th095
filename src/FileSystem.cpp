#include "Global.hpp"
#include "FileOpenSource.hpp"
#include "Main.hpp"
#include "SupervisorLockSlot.hpp"

#include <stdlib.h>
#include <string.h>

namespace th095
{

static __forceinline void EnterFileSystemCriticalSection(i32 id)
{
    EnterCriticalSection(&g_Supervisor.criticalSections[id]);
}

static __forceinline void LeaveFileSystemCriticalSection(i32 id)
{
    LeaveCriticalSection(&g_Supervisor.criticalSections[id]);
}

namespace FileSystem
{







LPBYTE Decrypt(LPBYTE data, i32 size, u8 xorValue, u8 xorValueIncrement,
               i32 chunkSize, i32 maxBytes)
{
    i32 copySize;
    i32 unused;
    i32 numUnencrypted;
    LPBYTE outputCursor;
    LPBYTE temp;
    i32 step;
    LPBYTE input;
    LPBYTE outputCursorBackup;

    unused = 0;
    numUnencrypted =
        size % chunkSize < chunkSize / 4 ? size % chunkSize : 0;
    copySize = maxBytes > size ? size : maxBytes;
    outputCursor = data;
    temp = (LPBYTE)malloc(copySize);
    input = temp;

    if (temp == NULL)
    {
        return data;
    }

    numUnencrypted += size & 1;
    size -= numUnencrypted;
    memcpy(temp, data, copySize);

    while (size > 0 && maxBytes > 0)
    {
        if (size < chunkSize)
        {
            chunkSize = size;
        }

        outputCursorBackup = outputCursor;
        outputCursor = &outputCursor[chunkSize - 1];
        for (step = (chunkSize + 1) / 2; step > 0;
             step--, input++)
        {
            *outputCursor = *input ^ xorValue;
            outputCursor -= 2;
            xorValue += xorValueIncrement;
        }

        outputCursor = &outputCursorBackup[chunkSize - 2];
        for (step = chunkSize / 2; step > 0;
             step--, input++)
        {
            *outputCursor = *input ^ xorValue;
            outputCursor -= 2;
            xorValue += xorValueIncrement;
        }

        size -= chunkSize;
        outputCursor = &outputCursorBackup[chunkSize];
        maxBytes -= chunkSize;
    }

    free(temp);
    return data;
}

LPBYTE Encrypt(LPBYTE data, i32 size, u8 xorValue, u8 xorValueIncrement,
               i32 chunkSize, i32 maxBytes)
{
    i32 copySize;
    i32 unused;
    LPBYTE inputCursorBackup;
    i32 numUnencrypted;
    LPBYTE outputCursor;
    LPBYTE work;
    i32 index;
    LPBYTE inputCursor;

    unused = 0;
    numUnencrypted =
        size % chunkSize < chunkSize / 4 ? size % chunkSize : 0;
    copySize = maxBytes > size ? size : maxBytes;
    outputCursor = data;
    work = (LPBYTE)malloc(copySize);
    inputCursor = work;

    if (work == NULL)
    {
        return data;
    }

    numUnencrypted += size & 1;
    size -= numUnencrypted;
    memcpy(work, data, copySize);

    while (size > 0 && maxBytes > 0)
    {
        if (size < chunkSize)
        {
            chunkSize = size;
        }

        inputCursorBackup = inputCursor;
        inputCursor = &inputCursor[chunkSize - 1];
        for (index = (chunkSize + 1) / 2; index > 0;
             index--, outputCursor++)
        {
            *outputCursor = *inputCursor ^ xorValue;
            inputCursor -= 2;
            xorValue += xorValueIncrement;
        }

        inputCursor = &inputCursorBackup[chunkSize - 2];
        for (index = chunkSize / 2; index > 0;
             index--, outputCursor++)
        {
            *outputCursor = *inputCursor ^ xorValue;
            inputCursor -= 2;
            xorValue += xorValueIncrement;
        }

        size -= chunkSize;
        inputCursor = &inputCursorBackup[chunkSize];
        maxBytes -= chunkSize;
    }

    free(work);
    return data;
}

LPBYTE OpenFile(LPCSTR path, i32 *fileSize, BOOL loadFromDisk)
{
    HANDLE handle;
    LPBYTE data;
    DWORD byteCount;
    const char *entryName;
    i32 unused;

    unused = -1;

    EnterFileSystemCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]++;
    if (loadFromDisk == FILE_OPEN_ARCHIVE_ENTRY)
    {
        entryName = strrchr(path, '\\');
        if (entryName == NULL)
        {
            entryName = path;
        }
        else
        {
            entryName++;
        }
        // A forward slash in this suffix selects an archive key. If
        // none is found, retail keeps the original path, not the suffix.
        entryName = strrchr(entryName, '/');
        if (entryName == NULL)
        {
            entryName = path;
        }
        else
        {
            entryName++;
        }

        byteCount =
            g_PbgArchive.GetEntryDecompressedSize(entryName);
        if (fileSize != NULL)
        {
            *fileSize = byteCount;
        }
        if (byteCount == 0)
        {
            goto error;
        }
        if (byteCount != 0)
        {
            utils::DebugPrint("%s Decode ... \r\n", entryName);
            data = (LPBYTE)ZunMemory::Alloc(byteCount);
            if (data == NULL)
            {
                goto error;
            }
            g_PbgArchive.ReadDecompressEntry(entryName, data);
            LeaveFileSystemCriticalSection(SUPERVISOR_LOCK_FILE_IO);
            g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
            goto done;
        }
    }

    utils::DebugPrint("%s Load ... \r\n", path);
    handle = CreateFileA(
        path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (handle == INVALID_HANDLE_VALUE)
    {
        utils::DebugPrint("error : %s is not found.\r\n", path);
        goto error;
    }

    byteCount = GetFileSize(handle, NULL);
    data = (LPBYTE)ZunMemory::Alloc(byteCount);
    if (data == NULL)
    {
        utils::DebugPrint("error : %s allocation error.\r\n", path);
        CloseHandle(handle);
        goto error;
    }

    ReadFile(handle, data, byteCount, &byteCount, NULL);
    if (fileSize != NULL)
    {
        *fileSize = byteCount;
    }
    CloseHandle(handle);
    LeaveFileSystemCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
done:
    return data;

error:
    LeaveFileSystemCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
    return NULL;
}

BOOL CheckIfFileAlreadyExists(LPCSTR path)
{
    HANDLE handle;

    EnterFileSystemCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]++;
    handle = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                         OPEN_EXISTING,
                         FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL,
                         NULL);
    if (handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(handle);
        LeaveFileSystemCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return TRUE;
    }
    LeaveFileSystemCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
    return FALSE;
}

} // namespace FileSystem
} // namespace th095
