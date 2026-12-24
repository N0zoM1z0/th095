// The registration callback passes this request through Chain to WinMain.
enum SupervisorStartupRegistrationResult
{
    SUPERVISOR_STARTUP_RETRY_WITHOUT_VSYNC = -2,
};

// FUNCTION: TH095 0x00423E70.
i32 __fastcall Supervisor::AddedCallback(void *argument)
{
    g_AnmGameSpeed = 1.0f;
    g_Supervisor.InitializeViewports();
    g_Supervisor.totalPlayTime = timeGetTime();
    g_Rng.seed = (u16)g_Supervisor.totalPlayTime;
    g_AnmAlternateRng.seed = (u16)g_Supervisor.totalPlayTime;

    if (Supervisor::LoadDat() != ZUN_SUCCESS)
    {
        return ZUN_ERROR;
    }

    g_Supervisor.backbufferClearColor = COLOR_BLACK;
    InitializeScoreData();
    g_AnmManager->LoadSurface(SUPERVISOR_STARTUP_BACKGROUND_SURFACE, "title/th08logo.jpg");
    g_Supervisor.suppressFpsDisplay = 1;

    if (!g_Supervisor.disableVsync && Supervisor::CheckFps() != ZUN_SUCCESS)
    {
        g_AnmManager->ReleaseSurface(0);
        return SUPERVISOR_STARTUP_RETRY_WITHOUT_VSYNC;
    }

    StartSoundLoadThread();
    Supervisor::StartInputWorker();
    static_cast<Supervisor *>(argument)->loadingAnm = g_AnmManager->LoadAnm(ANM_RESOURCE_SLOT_LOADING, "nowloading.anm");
    if (static_cast<Supervisor *>(argument)->loadingAnm == NULL)
    {
        g_AnmManager->ReleaseSurface(0);
        return ZUN_ERROR;
    }

    g_AnmManager->SetupVertexBuffer();
    TextRenderer::CreateTextBuffer();

    Float3 position(500.0f, 440.0f, 0.0f);
    g_Supervisor.SetupLoadingVms(&position);
    g_Supervisor.startupThreadState = SUPERVISOR_STARTUP_PHASE_RUNNING;
    g_Supervisor.StartReplayScan(
        Supervisor::StartupThread, argument);
    return ZUN_SUCCESS;
}
