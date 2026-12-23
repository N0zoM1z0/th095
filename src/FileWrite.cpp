#include "Main.hpp"
#include "SupervisorLockSlot.hpp"

#include <stdlib.h>

namespace th095
{
DIFFABLE_STATIC_ASSIGN(HANDLE, g_SharedOpenFileHandle) = INVALID_HANDLE_VALUE;

static __forceinline void EnterFileCriticalSection(i32 id)
{
    EnterCriticalSection(&g_Supervisor.criticalSections[id]);
}

static __forceinline void LeaveFileCriticalSection(i32 id)
{
    LeaveCriticalSection(&g_Supervisor.criticalSections[id]);
}

// Besides ZunResult, the writers report a short write separately.
enum { FILE_WRITE_INCOMPLETE = -2 };

// FUNCTION: TH095 0x0041AC50.
i32 FileSystem::WriteDataToFile(const char *path, void *data, size_t size)
{
    LPSTR errorMessage;
    HANDLE file;
    DWORD written;

    EnterFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]++;
    file = CreateFileA(
        path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&errorMessage), 0, NULL);
        utils::DebugPrint(
            "error : %s write error %s\r\n", path, errorMessage);
        LocalFree(errorMessage);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return ZUN_ERROR;
    }

    WriteFile(file, data, size, &written, NULL);
    if (static_cast<u32>(size) != written)
    {
        CloseHandle(file);
        utils::DebugPrint("error : %s write error\r\n", path);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return FILE_WRITE_INCOMPLETE;
    }

    CloseHandle(file);
    utils::DebugPrint("%s write ...\r\n", path);
    LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x0041ADC0.
i32 FileSystem::OpenWriteFile(char *path)
{
    LPSTR errorMessage;

    EnterFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]++;
    g_SharedOpenFileHandle = CreateFileA(
        path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
    {
        FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&errorMessage), 0, NULL);
        utils::DebugPrint(
            "error : %s write error %s\r\n", path, errorMessage);
        LocalFree(errorMessage);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return ZUN_ERROR;
    }

    utils::DebugPrint("%s open ...\r\n", path);
    return ZUN_SUCCESS;
}

namespace ReplayFile
{
// FUNCTION: TH095 0x0041AEA0.
i32 Open(char *path)
{
    LPSTR errorMessage;

    EnterFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]++;
    g_SharedOpenFileHandle = CreateFileA(
        path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
    {
        FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&errorMessage), 0, NULL);
        utils::DebugPrint(
            "error : %s write error %s\r\n", path, errorMessage);
        LocalFree(errorMessage);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return ZUN_ERROR;
    }

    utils::DebugPrint("%s open ...\r\n", path);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x0041B020.
void *Read(u32 size)
{
    void *data;
    DWORD read;

    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
        return NULL;

    data = malloc(size);
    if (data == NULL)
    {
        CloseHandle(g_SharedOpenFileHandle);
        return NULL;
    }

    ReadFile(
        g_SharedOpenFileHandle, data, size, &read, NULL);
    utils::DebugPrint("Read ...\r\n");
    return data;
}
} // namespace ReplayFile

// FUNCTION: TH095 0x0041AF80.
i32 FileSystem::WriteToOpenFile(void *data, u32 size)
{
    DWORD bytesWritten;

    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
        return ZUN_ERROR;

    WriteFile(
        g_SharedOpenFileHandle, data, size, &bytesWritten, NULL);
    if (size != bytesWritten)
    {
        CloseHandle(g_SharedOpenFileHandle);
        utils::DebugPrint("error : write error\r\n");
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return FILE_WRITE_INCOMPLETE;
    }

    utils::DebugPrint("write ...\r\n");
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x0041B090.
i32 FileSystem::CloseWriteFile()
{
    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
        return ZUN_SUCCESS;

    CloseHandle(g_SharedOpenFileHandle);
    utils::DebugPrint("close ...\r\n");
    LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
    return ZUN_SUCCESS;
}
} // namespace th095
