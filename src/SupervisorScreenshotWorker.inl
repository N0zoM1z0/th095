// Included by Main.cpp inside namespace th095.
#if defined(_WIN32)
// Keep the retail CRT entry conversion and token publication on Win32.
// With VC7.1 /Od, an inline reader adds a pointer home to TakeScreenshot.
#define ReadScreenshotWorkerToken(owner) ((owner)->screenshotWorkerToken)
#define ClearScreenshotWorkerToken() (g_Supervisor.screenshotWorkerToken = 0)

static __forceinline void BeginScreenshotWorker()
{
    g_Supervisor.screenshotWorkerToken =
        _beginthread((void (__cdecl *)(void *))Supervisor::ScreenshotThread,
                     0, NULL);
}
#else
static __forceinline u32 ReadScreenshotWorkerToken(const Supervisor *owner)
{
    return __atomic_load_n(&owner->screenshotWorkerToken, __ATOMIC_ACQUIRE);
}

static __forceinline void ClearScreenshotWorkerToken()
{
    WriteWorkerSignal(g_Supervisor.screenshotWorkerToken, 0);
}

static void ScreenshotCrtEntry(void *argument)
{
    Supervisor::ScreenshotThread(argument);
}

static void BeginScreenshotWorker()
{
    // A detached worker can finish before launch returns. Publish busy
    // first and leave it to the writer to clear the token after freeing data.
    WriteWorkerSignal(g_Supervisor.screenshotWorkerToken, 1);
    if (_beginthread(ScreenshotCrtEntry, 0, NULL) == static_cast<uintptr_t>(-1))
        Supervisor::ScreenshotThread(NULL);
}
#endif
