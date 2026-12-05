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

// FUNCTION: TH095 0x0041AC50.
i32 FileSystem::WriteDataToFile(const char *path, void *data, size_t size)
{
    struct WriteLocals
    {
        LPSTR errorMessage;
        HANDLE handle;
        DWORD bytesWritten;
    } locals;

    EnterFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]++;
    locals.handle = CreateFileA(
        path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, NULL);
    if (locals.handle == INVALID_HANDLE_VALUE)
    {
        FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, GetLastError(), 0x400,
            reinterpret_cast<LPSTR>(&locals.errorMessage), 0, NULL);
        utils::DebugPrint(
            "error : %s write error %s\r\n", path, locals.errorMessage);
        LocalFree(locals.errorMessage);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return -1;
    }

    WriteFile(locals.handle, data, size, &locals.bytesWritten, NULL);
    if (static_cast<u32>(size) != locals.bytesWritten)
    {
        CloseHandle(locals.handle);
        utils::DebugPrint("error : %s write error\r\n", path);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return -2;
    }

    CloseHandle(locals.handle);
    utils::DebugPrint("%s write ...\r\n", path);
    LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
    return 0;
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
            NULL, GetLastError(), 0x400,
            reinterpret_cast<LPSTR>(&errorMessage), 0, NULL);
        utils::DebugPrint(
            "error : %s write error %s\r\n", path, errorMessage);
        LocalFree(errorMessage);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return -1;
    }

    utils::DebugPrint("%s open ...\r\n", path);
    return 0;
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
            NULL, GetLastError(), 0x400,
            reinterpret_cast<LPSTR>(&errorMessage), 0, NULL);
        utils::DebugPrint(
            "error : %s write error %s\r\n", path, errorMessage);
        LocalFree(errorMessage);
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return -1;
    }

    utils::DebugPrint("%s open ...\r\n", path);
    return 0;
}

// FUNCTION: TH095 0x0041B020.
void *Read(u32 size)
{
    struct ReadLocals
    {
        void *data;
        DWORD bytesRead;
    } locals;

    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
        return NULL;

    locals.data = malloc(size);
    if (locals.data == NULL)
    {
        CloseHandle(g_SharedOpenFileHandle);
        return NULL;
    }

    ReadFile(
        g_SharedOpenFileHandle, locals.data, size, &locals.bytesRead, NULL);
    utils::DebugPrint("Read ...\r\n");
    return locals.data;
}
} // namespace ReplayFile

// FUNCTION: TH095 0x0041AF80.
i32 FileSystem::WriteToOpenFile(void *data, u32 size)
{
    DWORD bytesWritten;

    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
        return -1;

    WriteFile(
        g_SharedOpenFileHandle, data, size, &bytesWritten, NULL);
    if (size != bytesWritten)
    {
        CloseHandle(g_SharedOpenFileHandle);
        utils::DebugPrint("error : write error\r\n");
        LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
        return -2;
    }

    utils::DebugPrint("write ...\r\n");
    return 0;
}

// FUNCTION: TH095 0x0041B090.
i32 FileSystem::CloseWriteFile()
{
    if (g_SharedOpenFileHandle == INVALID_HANDLE_VALUE)
        return 0;

    CloseHandle(g_SharedOpenFileHandle);
    utils::DebugPrint("close ...\r\n");
    LeaveFileCriticalSection(SUPERVISOR_LOCK_FILE_IO);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FILE_IO]--;
    return 0;
}
} // namespace th095
