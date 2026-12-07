// A null wait in SoundPlayer::JoinThread means the second worker was not
// launched. Return WAIT_FAILED instead of dereferencing a non-handle.
#include <windows.h>

extern "C" DWORD __real_WaitForSingleObject(HANDLE, DWORD);
extern "C" DWORD __wrap_WaitForSingleObject(HANDLE handle, DWORD timeout)
{
    return handle == NULL ? (DWORD)-1 : __real_WaitForSingleObject(handle, timeout);
}
