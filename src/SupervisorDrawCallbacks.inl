enum SupervisorLoadingScreenValue
{
    SUPERVISOR_LOADING_SCREEN_INACTIVE = 0,
    SUPERVISOR_LOADING_SCREEN_VMS_ACTIVE = 1,
    SUPERVISOR_LOADING_SCREEN_COMPLETION_START = 2,
    SUPERVISOR_LOADING_SCREEN_PROMPT_START = 5,
    SUPERVISOR_LOADING_SCREEN_PROMPT_PULSE_TURN = 35,
    SUPERVISOR_LOADING_SCREEN_PROMPT_CYCLE_END = 65,
};

enum SupervisorStartupSurfaceSlotValue
{
    SUPERVISOR_STARTUP_BACKGROUND_SURFACE = 8,
};

static __forceinline void GetSupervisorAnmSurface(
    IDirect3DSurface8 **output, AnmManager *manager, i32 surfaceIndex)
{
    *output = manager->surfaces[surfaceIndex];
}

// FUNCTION: TH095 0x004235D0.
ChainCallbackResult __fastcall Supervisor::OnDraw2(void *argument)
{
    IDirect3DSurface8 *screen;
    i32 bottomColor;
    i32 color1;
    Float3 position;

    static_cast<Supervisor *>(argument)->ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
    if (g_Supervisor.backbufferClearColor != 0)
    {
        g_Supervisor.d3dDevice->Clear(
            0, NULL, D3DCLEAR_TARGET, g_Supervisor.backbufferClearColor, 1.0f, 0);
    }

    if (static_cast<Supervisor *>(argument)->loadingScreenState >= SUPERVISOR_LOADING_SCREEN_COMPLETION_START)
    {
        static_cast<Supervisor *>(argument)->loadingScreenState++;
        if (static_cast<Supervisor *>(argument)->loadingScreenState >= SUPERVISOR_LOADING_SCREEN_PROMPT_START)
        {
            position.x = 288.0f;
            position.y = 454.0f;
            position.z = 0.0f;
            g_AsciiManager.scaleX = 0.5f;
            g_AsciiManager.scaleY = 0.5f;
            if (static_cast<Supervisor *>(argument)->loadingScreenState < SUPERVISOR_LOADING_SCREEN_PROMPT_PULSE_TURN)
            {
                color1 = 255 - (((static_cast<Supervisor *>(argument)->loadingScreenState - SUPERVISOR_LOADING_SCREEN_PROMPT_START) << 7) / 30);
                g_AsciiManager.color.a = color1;
            }
            else
            {
                bottomColor = 255 - (((SUPERVISOR_LOADING_SCREEN_PROMPT_CYCLE_END - static_cast<Supervisor *>(argument)->loadingScreenState) << 7) / 30);
                g_AsciiManager.color.a = bottomColor;
            }
            g_AsciiManager.AddFormatText(&position, "Press Shot Button");
            g_AsciiManager.scaleX = 1.0f;
            g_AsciiManager.scaleY = 1.0f;
            g_AsciiManager.DrawStrings();
            g_AsciiManager.numStrings = 0;
            g_AsciiManager.numGuiStrings = 0;

            if (static_cast<Supervisor *>(argument)->loadingScreenState >= SUPERVISOR_LOADING_SCREEN_PROMPT_CYCLE_END)
            {
                static_cast<Supervisor *>(argument)->loadingScreenState = SUPERVISOR_LOADING_SCREEN_PROMPT_START;
            }
        }
    }

    if (static_cast<Supervisor *>(argument)->loadingScreenState != SUPERVISOR_LOADING_SCREEN_INACTIVE)
    {
        g_AnmManager->CopySurfaceToBackbuffer(SUPERVISOR_STARTUP_BACKGROUND_SURFACE, 0, 0, 0, 0);
    }
    else
    {
        GetSupervisorAnmSurface(&screen, g_AnmManager, SUPERVISOR_STARTUP_BACKGROUND_SURFACE);
        if (screen != NULL)
        {
            g_AnmManager->ReleaseSurface(SUPERVISOR_STARTUP_BACKGROUND_SURFACE);
        }
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00423790.
ChainCallbackResult __fastcall Supervisor::DrawFpsCounter(void *)
{
    D3DCOLOR textColor;
    Float3 place;
    f32 frameRate;

    g_Supervisor.CalculateFps();
    frameRate = g_Supervisor.currentFps;
    if (frameRate < 30.0f)
    {
        textColor = 0xff5050ff;
    }
    else
    {
        textColor = frameRate < 40.0f ? 0xffa0a0ff : 0xffffffff;
    }

    g_AsciiManager.color.color = textColor;
    place.x = 288.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    g_AsciiManager.AddFormatText(
        &place, "%2.1ffps", frameRate);
    g_AsciiManager.color.color = 0xffffffff;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}
