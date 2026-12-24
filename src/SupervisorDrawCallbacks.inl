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

// The "Press Shot Button" prompt blinks by dropping to half alpha and back.
#define SUPERVISOR_PROMPT_X 288.0f
#define SUPERVISOR_PROMPT_Y 454.0f
#define SUPERVISOR_PROMPT_SCALE 0.5f
enum
{
    SUPERVISOR_PROMPT_ALPHA_SHIFT = 7,
    SUPERVISOR_PROMPT_HALF_CYCLE_FRAMES = 30,
};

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
            position.x = SUPERVISOR_PROMPT_X;
            position.y = SUPERVISOR_PROMPT_Y;
            position.z = 0.0f;
            g_AsciiManager.scaleX = SUPERVISOR_PROMPT_SCALE;
            g_AsciiManager.scaleY = SUPERVISOR_PROMPT_SCALE;
            if (static_cast<Supervisor *>(argument)->loadingScreenState < SUPERVISOR_LOADING_SCREEN_PROMPT_PULSE_TURN)
            {
                color1 = 255 - (((static_cast<Supervisor *>(argument)->loadingScreenState -
                                  SUPERVISOR_LOADING_SCREEN_PROMPT_START)
                                 << SUPERVISOR_PROMPT_ALPHA_SHIFT) /
                                SUPERVISOR_PROMPT_HALF_CYCLE_FRAMES);
                g_AsciiManager.color.a = color1;
            }
            else
            {
                bottomColor = 255 - (((SUPERVISOR_LOADING_SCREEN_PROMPT_CYCLE_END -
                                       static_cast<Supervisor *>(argument)->loadingScreenState)
                                      << SUPERVISOR_PROMPT_ALPHA_SHIFT) /
                                SUPERVISOR_PROMPT_HALF_CYCLE_FRAMES);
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

#define SUPERVISOR_FPS_TEXT_X 288.0f
#define SUPERVISOR_FPS_LOW_CUTOFF 30.0f
#define SUPERVISOR_FPS_NORMAL_CUTOFF 40.0f
#define SUPERVISOR_FPS_LOW_COLOR 0xff5050ff
#define SUPERVISOR_FPS_MID_COLOR 0xffa0a0ff

// FUNCTION: TH095 0x00423790.
ChainCallbackResult __fastcall Supervisor::DrawFpsCounter(void *)
{
    D3DCOLOR textColor;
    Float3 place;
    f32 frameRate;

    g_Supervisor.CalculateFps();
    frameRate = g_Supervisor.currentFps;
    if (frameRate < SUPERVISOR_FPS_LOW_CUTOFF)
    {
        textColor = SUPERVISOR_FPS_LOW_COLOR;
    }
    else
    {
        textColor = frameRate < SUPERVISOR_FPS_NORMAL_CUTOFF
                        ? SUPERVISOR_FPS_MID_COLOR
                        : COLOR_WHITE;
    }

    g_AsciiManager.color.color = textColor;
    place.x = SUPERVISOR_FPS_TEXT_X;
    place.y = 0.0f;
    place.z = 0.0f;
    g_AsciiManager.AddFormatText(
        &place, "%2.1ffps", frameRate);
    g_AsciiManager.color.color = COLOR_WHITE;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}
