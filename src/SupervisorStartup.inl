// FUNCTION: TH095 0x00423FB0.
i32 Supervisor::LoadDat()
{
    i32 versionSize;
    char versionFileName[128];

    if (g_PbgArchive.Load("th095.dat"))
    {
        sprintf(versionFileName, "th095_%.4x%c.ver", 0x102, 'a');
        g_Supervisor.versionData =
            FileSystem::OpenFile(versionFileName, &versionSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
        g_Supervisor.versionDataSize = versionSize;
        if (g_Supervisor.versionData == NULL)
        {
            g_GameErrorContext.Fatal(
                "error : \x83\x66\x81\x5b\x83\x5e\x82\xcc\x83\x6f\x81\x5b\x83\x57\x83\x87\x83\x93\x82\xaa\x88\xe1\x82\xa2\x82\xdc\x82\xb7\r\n");
            return ZUN_ERROR;
        }
    }
    else
    {
        g_GameErrorContext.Fatal(
            "error : \x83\x66\x81\x5b\x83\x5e\x83\x74\x83\x40\x83\x43\x83\x8b\x82\xaa\x91\xb6\x8d\xdd\x82\xb5\x82\xdc\x82\xb9\x82\xf1\r\n");
        return ZUN_ERROR;
    }
    return ZUN_SUCCESS;
}

enum SupervisorRefreshCalibration
{
    STARTUP_REFRESH_FRAME_LIMIT = 600,
    STARTUP_REFRESH_SAMPLE_LIMIT = 8,
    STARTUP_REFRESH_MIN_SAMPLE_COUNT = 2,
    STARTUP_REFRESH_SAMPLE_STORAGE_COUNT = 30,
    STARTUP_REFRESH_MIN_SAMPLE_FPS = 57,
    STARTUP_REFRESH_RETRY_AT_FPS = 65,
    STARTUP_REFRESH_NO_ESTIMATE_FPS = 1000,
};

// A sampling window closes after half a second; longer ones are discarded.
#define STARTUP_REFRESH_SAMPLE_SECONDS 0.5
#define STARTUP_REFRESH_DISCARD_SECONDS 0.7

#pragma var_order(presentCount, framesPerSample, lastTime, rateSamples, recordedSamples, sampleEnd, elapsedTime,    \
                  frameRate, averageIndex, fpsSum)
// FUNCTION: TH095 0x00424050.
i32 Supervisor::CheckFps()
{
    // Declaration order matters inside one VC7.1 name bucket.
    f64 lastTime;
    i32 framesPerSample;
    i32 presentCount;
    f64 sampleEnd;
    i32 recordedSamples;
    f32 rateSamples[STARTUP_REFRESH_SAMPLE_STORAGE_COUNT];
    f64 elapsedTime;
    f64 frameRate;
    f32 fpsSum;
    i32 averageIndex;

    presentCount = 0;
    framesPerSample = 0;
    lastTime = 0.0;
    recordedSamples = 0;
    lastTime = g_GameWindow.GetTimestamp();

    while (presentCount < STARTUP_REFRESH_FRAME_LIMIT && recordedSamples < STARTUP_REFRESH_SAMPLE_LIMIT)
    {
        g_Supervisor.d3dDevice->BeginScene();
        g_AnmManager->CopySurfaceToBackbuffer(SUPERVISOR_STARTUP_BACKGROUND_SURFACE, 0, 0, 0, 0);
        g_Supervisor.d3dDevice->EndScene();
        if (g_Supervisor.d3dDevice->Present(NULL, NULL, NULL, NULL) < 0)
        {
            g_Supervisor.d3dDevice->Reset(&g_Supervisor.presentParameters);
        }

        presentCount++;
        sampleEnd = g_GameWindow.GetTimestamp();
        framesPerSample++;
        elapsedTime = sampleEnd - lastTime;
        // Overlong windows are discarded before the half-second sample test.
        if (elapsedTime >= STARTUP_REFRESH_DISCARD_SECONDS)
        {
            lastTime = sampleEnd;
            framesPerSample = 0;
        }
        else if (elapsedTime >= STARTUP_REFRESH_SAMPLE_SECONDS)
        {
            frameRate = (f64)framesPerSample / elapsedTime;
            if (frameRate >= STARTUP_REFRESH_MIN_SAMPLE_FPS)
            {
                rateSamples[recordedSamples] = (f32)frameRate;
                recordedSamples++;
            }
            lastTime = sampleEnd;
            framesPerSample = 0;
        }
    }

    if (!g_Supervisor.config.options.disableVsync)
    {
        fpsSum = 0.0f;
        if (recordedSamples >= STARTUP_REFRESH_MIN_SAMPLE_COUNT)
        {
            for (averageIndex = 0; averageIndex < recordedSamples; averageIndex++)
            {
                fpsSum += rateSamples[averageIndex];
            }
            fpsSum /= averageIndex;
        }
        else
        {
            fpsSum = STARTUP_REFRESH_NO_ESTIMATE_FPS;
        }

        if (fpsSum >= STARTUP_REFRESH_RETRY_AT_FPS)
        {
            g_GameErrorContext.Log(
                "\x90\x82\x92\xbc\x93\xaf\x8a\xfa\x82\xaa\x8e\xe6\x82\xea\x82\xc4\x82\xc8"
                "\x82\xa2\x82\xa9\x81\x41\x83\x8a\x83\x74\x83\x8c\x83\x62\x83\x56\x83\x85"
                "\x83\x8c\x81\x5b\x83\x67\x82\xaa\x8d\x82\x82\xb7\x82\xac\x82\xdc\x82\xb7"
                "\x81\x42\r\n");
            g_GameErrorContext.Log(
                "\x8b\xad\x90\xa7\x82\x55\x82\x4f\x83\x74\x83\x8c\x81\x5b\x83\x80\x83\x82"
                "\x81\x5b\x83\x68\x82\xc5\x93\xae\x8d\xec\x82\xb5\x82\xdc\x82\xb7\r\n");
            g_Supervisor.disableVsync = 1;
            return SUPERVISOR_STARTUP_RETRY_WITHOUT_VSYNC;
        }
    }
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x004242B0.
void __fastcall Supervisor::StartupThread(void *s)
{
    f32 volume;

    g_AnmGameSpeed = 1.0f;
    g_Supervisor.suppressFpsDisplay = 0;
    g_Supervisor.screenTransitionCountdown = 0;
    g_Supervisor.textAnm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_TEXT, "text.anm");
    if (g_Supervisor.textAnm == NULL)
    {
        goto error;
    }

    if (AsciiManager::RegisterChain() != 0)
    {
        g_GameErrorContext.Log(
            "error : \x95\xb6\x8e\x9a\x82\xcc\x8f\x89\x8a\xfa\x89\xbb\x82\xc9\x8e\xb8\x94\x73\x82\xb5\x82\xdc\x82\xb5\x82\xbd\r\n");
        goto error;
    }

    if (g_SoundPlayer.LoadFmt("bgm/thbgm.fmt") != 0)
    {
        g_GameErrorContext.Log(
            "error : BGM \x82\xcc\x8f\x89\x8a\xfa\x89\xbb\x82\xc9\x8e\xb8\x94\x73\x82\xb5\x82\xdc\x82\xb5\x82\xbd\r\n");
    }

    g_SoundPlayer.bgmVolume = g_Supervisor.config.musicVolume;
    g_SoundPlayer.sfxVolume = g_Supervisor.config.sfxVolume;
    volume = (f32)g_SoundPlayer.bgmVolume / (f32)SOUNDPLAYER_VOLUME_PERCENT;
    if (g_SoundPlayer.sfxVolume != 0)
    {
        volume = 1.0f - volume;
        volume *= volume;
        volume *= volume;
        volume = 1.0f - volume;
        g_SoundPlayer.unconsumedBgmAttenuation =
            (i32)((f32)-SOUNDPLAYER_MAX_VOLUME * volume) + SOUNDPLAYER_MAX_VOLUME;
    }
    else
    {
        g_SoundPlayer.unconsumedBgmAttenuation = SOUNDPLAYER_SILENT_VOLUME;
    }

    if (g_Supervisor.flags.dummyMidiTimerEnabled)
    {
        g_Supervisor.dummyMidiTimer = new DummyMidiTimer();
        if (g_Supervisor.dummyMidiTimer != NULL)
        {
            g_Supervisor.dummyMidiTimer->StartTimer();
        }
    }

    g_Supervisor.ThreadClose();
    g_Supervisor.startupThreadState = SUPERVISOR_STARTUP_PHASE_IDLE;
    g_Supervisor.flags.unknownBit8 = 0;
    WriteWorkerSignal(g_Supervisor.replayScanWorker.active, 0);
    WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal, 1);
    return;

error:
    g_Supervisor.ThreadClose();
    g_Supervisor.startupThreadState = SUPERVISOR_STARTUP_PHASE_FAILED;
    g_Supervisor.flags.receivedCloseMsg = 1;
    WriteWorkerSignal(g_Supervisor.replayScanWorker.active, 0);
    WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal, 1);
}
