// Translate compatibility API paths without changing the shared CPbgFile body.
#include <windows.h>
#include <algorithm>
#include <string>
#include <limits.h>

extern "C" DWORD __real_GetModuleFileNameA(HMODULE, LPSTR, DWORD);
extern "C" HANDLE __real_CreateFileA(LPCSTR, DWORD, DWORD, LPVOID, DWORD, DWORD, HANDLE);

extern "C" DWORD __wrap_GetModuleFileNameA(HMODULE module, LPSTR out, DWORD size)
{
    char native[PATH_MAX];
    DWORD count = __real_GetModuleFileNameA(module, native, sizeof(native));
    if (count == 0 || count + 2 >= size)
    {
        if (size != 0)
            out[0] = '\0';
        return 0;
    }
    // The Win32-facing consumer resolves relative names against this path.
    out[0] = 'Z';
    out[1] = ':';
    for (DWORD i = 0; i < count; ++i)
        out[i + 2] = native[i] == '/' ? '\\' : native[i];
    out[count + 2] = '\0';
    return count + 2;
}

extern "C" HANDLE __wrap_CreateFileA(LPCSTR path, DWORD access, DWORD share, LPVOID security,
                                      DWORD disposition, DWORD flags, HANDLE fileTemplate)
{
    if (path[0] == 'Z' && path[1] == ':' && path[2] == '\\')
        path += 2;
    std::string native(path);
    std::replace(native.begin(), native.end(), '\\', '/');
    return __real_CreateFileA(native.c_str(), access, share, security, disposition, flags, fileTemplate);
}
