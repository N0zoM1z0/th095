#include "Playfield.hpp"
#include "ZunColor.hpp"
#include "Main.hpp"
#include "AnmDrawLayer.hpp"
#include "FileOpenSource.hpp"
#include "AnmResourceSlot.hpp"
#include "Midi.hpp"
#include "SupervisorLockSlot.hpp"

#include "AnmManager.hpp"
#include "AsciiManager.hpp"
#include "Controller.hpp"
#include "GameConfigWireValues.hpp"
#include "FrontEndController.hpp"
#include "PhotoGameTask.hpp"
#include "ResultScreen.hpp"
#include "SoundPlayer.hpp"
#include "SupervisorViewportSlot.hpp"
#include "TextRenderer.hpp"
#include "pbg/PbgArchive.hpp"
#include <direct.h>
#include <math.h>
#include <mmsystem.h>
#include <process.h>
#include <shlguid.h>
#include <shobjidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winnls32.h>

using namespace th095;

namespace th095
{

DIFFABLE_STATIC(GameWindow, g_GameWindow);
// Target 0x004C45E4 is a zero-initialized process-lifetime HANDLE slot.  The
// single-instance check owns its CreateMutexA publication and all reads.
DIFFABLE_STATIC(HANDLE, g_ExclusiveMutex);
i32 g_FpsClockAnomalyCount;
f64 g_LastFpsTimestamp;

// Target .rdata 0x00495A10.  Keep the Shift-JIS title bytes explicit so the
// source is independent of the host compiler's execution character set.
char g_WindowTitle[] =
    "\x93\x8c\x95\xfb\x95\xb6\x89\xd4\x92\x9f\x81\x40\x81\x60 "
    "Shoot the Bullet. ver 1.02a";

// Target 0x004C4658 is a standalone 0x18-byte ReplayScanWorker. Its static
// initializer at 0x00494060 uses the ICF-folded four-dword constructor at
// 0x00454E50; atexit 0x00494280 calls ReplayScanWorker::~ReplayScanWorker.
// It shares the worker type and behavior with Supervisor's two embedded
// instances, but remains a distinct process-lifetime storage owner.
DIFFABLE_STATIC(ReplayScanWorker, g_SupervisorInputWorker);

extern PbgArchive g_PbgArchive;

// Target 0x004C4648 and 0x004C4654 are the three loading VM handles and the
// loading-transition effect pointer immediately before g_Supervisor.  Main's
// Supervisor loading methods own every read/write of these zero-filled slots.
// The loading screen's three animations.
enum SupervisorLoadingVm
{
    SUPERVISOR_LOADING_VM_PRAYER_TEXT = 0,
    SUPERVISOR_LOADING_VM_NOW_LOADING_TEXT = 1,
    SUPERVISOR_LOADING_VM_FLOWER = 2,
    SUPERVISOR_LOADING_VM_COUNT = 3,
};
DIFFABLE_STATIC_ARRAY(AnmVmId, SUPERVISOR_LOADING_VM_COUNT, g_SupervisorLoadingVms);
DIFFABLE_STATIC(ScreenEffect *, g_SupervisorScreenEffect);

void InitializeScoreData();
void ReleaseScoreData();
HANDLE StartSoundLoadThread();
i32 ReleasePhotoBulletAnm();
i32 ReleasePhotoAnm();
i32 ReleasePhotoFrontAnm();
i32 ReleasePhotoPlayerAnm();
}

// Messages drained before a restart.
#define GAME_RESTART_MESSAGE_PUMPS 60
#define GAME_SNAPSHOT_FILE_LIMIT 1000
#define GAME_REFRESH_RATE_HZ 60
// The 3D camera of window creation looks at the middle of the screen.
#define GAME_CAMERA_NEAR_PLANE 100.0f
#define GAME_CAMERA_FAR_PLANE 10000.0f
// Devices with textures no wider than this log a warning.
#define GAME_SMALL_TEXTURE_WIDTH 256
#define GAME_ALPHA_TEST_REFERENCE 4
#define GAME_FOG_START 1000.0f
#define GAME_FOG_END 5000.0f

#pragma var_order(d3dDeviceStatus, message, runResult, retryIndex)
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPTSTR pCmdLine, int nCmdShow)
{
    HRESULT d3dDeviceStatus;
    i32 retryIndex;
    i32 runResult;
    MSG message;

    runResult = RENDER_RESULT_KEEP_RUNNING;
    g_Supervisor.instance = hInstance;

    SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &g_GameWindow.savedScreenSaverActive, 0);
    SystemParametersInfoA(SPI_GETLOWPOWERACTIVE, 0, &g_GameWindow.savedLowPowerActive, 0);
    SystemParametersInfoA(SPI_GETPOWEROFFACTIVE, 0, &g_GameWindow.savedPowerOffActive, 0);
    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, 0, NULL, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETLOWPOWERACTIVE, 0, NULL, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETPOWEROFFACTIVE, 0, NULL, SPIF_SENDCHANGE);

    g_Supervisor.InitializeCriticalSections();
    g_GameErrorContext.Log(
        "\x93\x8c\x95\xfb\x93\xae\x8d\xec\x8b\x4c\x98\x5e\x20\x2d\x2d\x2d\x2d\x2d\x2d\x2d"
        "\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d"
        "\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d\x2d"
        "\x20\r\n");

    if (GameWindow::CheckForRunningGameInstance(hInstance) == ZUN_ERROR)
        goto stop;

    if (g_Supervisor.LoadConfig("th095.cfg") != ZUN_SUCCESS)
        goto stop;

    QueryPerformanceFrequency(&g_GameWindow.performanceFrequency);
    QueryPerformanceCounter(&g_GameWindow.performanceStart);

restart:
    if (GameWindow::InitD3DInterface())
        goto stop;

    if (GameWindow::CreateGameWindow(hInstance))
        goto stop;

    g_SoundPlayer.Initialize(g_GameWindow.window);

    if (GameWindow::InitD3DRendering())
        goto stop;

    Controller::GetJoystickCaps();
    Controller::ResetKeyboard();

    g_AnmManager = new AnmManager();

    if (g_Supervisor.config.windowed == 0)
    {
        WINNLSEnableIME(NULL, FALSE);
        ShowCursor(FALSE);
        SetCursor(NULL);
    }

    g_GameWindow.timeOrigin = 0.0;
    g_GameWindow.lastTimestamp = g_GameWindow.currentTimestamp = g_GameWindow.lastFrameTime =
        g_GameWindow.timeOrigin = g_GameWindow.GetTimestamp();

    runResult = Supervisor::RegisterChain();
    if (runResult != RENDER_RESULT_KEEP_RUNNING)
    {
        if (runResult == RENDER_RESULT_EXIT_ERROR)
            goto releaseGame;
        runResult = RENDER_RESULT_RESTART;
        goto releaseGame;
    }

    runResult = RENDER_RESULT_KEEP_RUNNING;
    g_GameWindow.framesSinceRedraw = GAME_WINDOW_STARTUP_FRAME_DELAY;

    while (!g_GameWindow.windowIsClosing)
    {
        if (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        else
        {
            d3dDeviceStatus = g_Supervisor.d3dDevice->TestCooperativeLevel();
            if (d3dDeviceStatus == D3D_OK)
            {
                runResult = g_GameWindow.Render();
                if (runResult != RENDER_RESULT_KEEP_RUNNING)
                    break;
                g_Supervisor.flags.d3dDeviceNeedsReset = 0;
            }
            else if (d3dDeviceStatus == D3DERR_DEVICENOTRESET)
            {
                g_AnmManager->ReleaseSurfaces();
                if (g_Supervisor.d3dDevice->Reset(&g_Supervisor.presentParameters) != D3D_OK)
                    break;
                GameWindow::ResetRenderState();
                g_Supervisor.screenTransitionCountdown =
                    SUPERVISOR_COUNTDOWN_AFTER_DEVICE_RESET;
                g_Supervisor.flags.d3dDeviceNeedsReset = 1;
            }
        }
    }

releaseGame:
    g_Chain.Release();
    while (g_SoundPlayer.ProcessQueues() != 0)
        ;

stop:
    g_SoundPlayer.RequestThreadStop();
    g_SoundPlayer.JoinThread();
    g_SoundPlayer.Release();

    delete g_AnmManager;
    g_AnmManager = NULL;

    if (g_Supervisor.d3dDevice != NULL)
        g_Supervisor.d3dDevice->Reset(&g_Supervisor.presentParameters);

    if (g_Supervisor.d3dDevice != NULL)
    {
        g_Supervisor.d3dDevice->Release();
        g_Supervisor.d3dDevice = NULL;
    }

    if (g_Supervisor.d3dInterface != NULL)
    {
        g_Supervisor.d3dInterface->Release();
        g_Supervisor.d3dInterface = NULL;
    }

    if (g_GameWindow.window != NULL)
    {
        ShowWindow(g_GameWindow.window, SW_HIDE);
        MoveWindow(g_GameWindow.window, 0, 0, 0, 0, FALSE);
        DestroyWindow(g_GameWindow.window);
        g_GameWindow.window = NULL;
    }

    ShowCursor(TRUE);

    if (runResult == RENDER_RESULT_RESTART)
    {
        g_GameErrorContext.ResetContext();
        g_GameErrorContext.Log(
            "\x8d\xc4\x8b\x4e\x93\xae\x82\xf0\x97\x76\x82\xb7\x82\xe9\x83\x49\x83\x76\x83\x56"
            "\x83\x87\x83\x93\x82\xaa\x95\xcf\x8d\x58\x82\xb3\x82\xea\x82\xbd\x82\xcc\x82\xc5"
            "\x8d\xc4\x8b\x4e\x93\xae\x82\xb5\x82\xdc\x82\xb7\r\n");

        if (g_Supervisor.config.windowed == 0)
            WINNLSEnableIME(NULL, TRUE);

        for (retryIndex = 0; retryIndex < GAME_RESTART_MESSAGE_PUMPS;)
        {
            if (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
            retryIndex++;
        }
        goto restart;
    }

    FileSystem::WriteDataToFile("th095.cfg", &g_Supervisor.config, sizeof(g_Supervisor.config));

    if (g_Supervisor.midiOutput != NULL)
    {
        g_Supervisor.midiOutput->StopPlayback();
        delete g_Supervisor.midiOutput;
        g_Supervisor.midiOutput = NULL;
    }

    g_GameErrorContext.Flush();
    g_Supervisor.DeleteCriticalSections();

    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, g_GameWindow.savedScreenSaverActive, NULL, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETLOWPOWERACTIVE, g_GameWindow.savedLowPowerActive, NULL, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETPOWEROFFACTIVE, g_GameWindow.savedPowerOffActive, NULL, SPIF_SENDCHANGE);
    WINNLSEnableIME(NULL, TRUE);
    return 0;
}

#include "GameWindowRender.inl"

inline u16 WasPressed(u16 buttons)
{
    return g_ControllerInputSlots[0].pressed & buttons;
}

#pragma var_order(count, snapshotPath)
void GameWindow::Present()
{
    i32 count;
    char snapshotPath[0x100];

    if (g_Supervisor.d3dDevice->Present(NULL, NULL, NULL, NULL) < 0)
    {
        g_AnmManager->ReleaseSurfaces();
        g_Supervisor.d3dDevice->Reset(&g_Supervisor.presentParameters);
        ResetRenderState();
        g_Supervisor.screenTransitionCountdown =
            SUPERVISOR_COUNTDOWN_AFTER_PRESENT_FAILURE;
    }

    g_AnmManager->TakeScreenshots();
    if (WasPressed(TH_BUTTON_HOME) != 0)
    {
        _mkdir("snapshot");
        for (count = 0; count < GAME_SNAPSHOT_FILE_LIMIT; count++)
        {
            sprintf(snapshotPath, "snapshot/th%.3d.bmp", count);
            if (!FileSystem::CheckIfFileAlreadyExists(snapshotPath))
                break;
        }
        if (count < GAME_SNAPSHOT_FILE_LIMIT)
            g_Supervisor.TakeScreenshot(snapshotPath);
    }
}

#pragma var_order(performanceCounterValue, timestamp)
f64 GameWindow::GetTimestamp()
{
    LARGE_INTEGER performanceCounterValue;
    f64 timestampValue;
    f64 timestamp;

    g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
    g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]++;

    if (g_GameWindow.performanceFrequency.QuadPart != 0)
    {
        QueryPerformanceCounter(&performanceCounterValue);
        timestampValue = (f64)(performanceCounterValue.QuadPart - g_GameWindow.performanceStart.QuadPart) /
                         (f64)g_GameWindow.performanceFrequency.QuadPart;
        if (g_GameWindow.timeOrigin > timestampValue)
            g_GameWindow.timeOrigin = timestampValue;

        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]--;
        return timestampValue - g_GameWindow.timeOrigin;
    }
    else
    {
        timeBeginPeriod(1);
        timestamp = (f64)timeGetTime();
        timeEndPeriod(1);
        if (g_GameWindow.timeOrigin > timestamp)
            g_GameWindow.timeOrigin = timestamp;
        timestampValue = g_GameWindow.timeOrigin * 1000.0;
        timestampValue = (timestamp - timestampValue) / 1000.0;

        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]--;
        return timestampValue;
    }
}

i32 GameWindow::InitD3DInterface()
{
    g_Supervisor.d3dInterface = Direct3DCreate8(D3D_SDK_VERSION);
    if (g_Supervisor.d3dInterface == NULL)
    {
        g_GameErrorContext.Fatal(
            "Direct3D \x83\x49\x83\x75\x83\x57\x83\x46\x83\x4e\x83\x67\x82\xcd"
            "\x89\xbd\x8c\xcc\x82\xa9\x8d\xec\x90\xac\x8f\x6f\x97\x88\x82\xc8"
            "\x82\xa9\x82\xc1\x82\xbd\r\n");
        return TRUE;
    }
    return FALSE;
}

#pragma var_order(height, width, baseClass)
i32 GameWindow::CreateGameWindow(HINSTANCE instance)
{
    WNDCLASSA baseClass;
    i32 width;
    i32 height;

    ZeroMemory(&baseClass, sizeof(baseClass));
    baseClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    baseClass.hCursor = LoadCursorA(NULL, IDC_ARROW);
    baseClass.hInstance = instance;
    baseClass.lpfnWndProc = WindowProc;
    g_GameWindow.windowIsActive = TRUE;
    g_GameWindow.windowIsInactive = FALSE;
    baseClass.lpszClassName = "BASE";
    RegisterClassA(&baseClass);

    if (g_Supervisor.config.windowed == 0)
    {
        width = GAME_SCREEN_WIDTH;
        height = GAME_SCREEN_HEIGHT;
        g_GameWindow.window = CreateWindowExA(0, "BASE", g_WindowTitle, WS_OVERLAPPEDWINDOW, 0, 0,
                                              width, height, NULL, NULL, instance, NULL);
    }
    else
    {
        width = GetSystemMetrics(SM_CXDLGFRAME) * 2 + GAME_SCREEN_WIDTH;
        height = GetSystemMetrics(SM_CYDLGFRAME) * 2 + GetSystemMetrics(SM_CYCAPTION) + GAME_SCREEN_HEIGHT;
        g_GameWindow.window = CreateWindowExA(0, "BASE", g_WindowTitle,
                                              WS_VISIBLE | WS_MINIMIZEBOX | WS_SYSMENU, CW_USEDEFAULT,
                                              CW_USEDEFAULT, width, height, NULL, NULL, instance, NULL);
    }

    g_Supervisor.gameWindow = g_GameWindow.window;
    if (g_GameWindow.window == NULL)
    {
        return TRUE;
    }

    ActivateWindow(g_GameWindow.window);
    return FALSE;
}

LRESULT __stdcall GameWindow::WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_ERASEBKGND:
        return 1;
    case MM_MOM_DONE:
        if (g_Supervisor.midiOutput != NULL)
            g_Supervisor.midiOutput->UnprepareHeader((LPMIDIHDR)lparam);
        break;
    case WM_ACTIVATEAPP:
        g_GameWindow.windowIsActive = wparam;

        if (g_GameWindow.windowIsActive)
        {
            g_GameWindow.windowIsInactive = false;
        }
        else
        {
            g_GameWindow.windowIsInactive = true;
        }
        break;
    case WM_SETCURSOR:
        if (g_Supervisor.config.windowed == 0)
        {
            if (g_GameWindow.windowIsInactive)
            {
                SetCursor(LoadCursorA(NULL, IDC_ARROW));
                ShowCursor(TRUE);
            }
            else
            {
                ShowCursor(FALSE);
                SetCursor(NULL);
            }
        }
        else
        {
            SetCursor(LoadCursorA(NULL, IDC_ARROW));
            ShowCursor(TRUE);
        }
        return 1;
    case WM_CLOSE:
        g_Supervisor.flags.receivedCloseMsg = true;
        return 1;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

// D3D8 uses zero to request the adapter's default fullscreen refresh rate.
static const UINT D3D8_DEFAULT_FULLSCREEN_REFRESH_RATE = 0;

#pragma var_order(refreshRateRejected, usingHal, mode, presentationParameters, cameraZ, \
                  centerY, viewportHalfWidth, screenAspect, viewAngle)
i32 GameWindow::InitD3DRendering()
{
    f32 viewAngle;
    f32 cameraZ;
    D3DPRESENT_PARAMETERS presentationParameters;
    i32 refreshRateRejected;
    f32 screenAspect;
    f32 centerY;
    f32 viewportHalfWidth;
    D3DDISPLAYMODE mode;
    u8 usingHal;

    usingHal = TRUE;
    memset(&presentationParameters, 0, sizeof(presentationParameters));
    g_Supervisor.d3dInterface->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode);

    if (g_Supervisor.config.windowed == 0)
    {
        if (g_Supervisor.config.options.force16BitTextures)
        {
            presentationParameters.BackBufferFormat = D3DFMT_R5G6B5;
            g_Supervisor.config.colorMode16bit = GAME_COLOR_MODE_16_BIT;
        }
        else
        {
            if (g_Supervisor.config.colorMode16bit == GAME_COLOR_MODE_UNSET)
            {
                presentationParameters.BackBufferFormat = D3DFMT_X8R8G8B8;
                g_Supervisor.config.colorMode16bit = GAME_COLOR_MODE_32_BIT;
                g_GameErrorContext.Log(
                    "\x8f\x89\x89\xf1\x8b\x4e\x93\xae\x81\x41\x89\xe6\x96\xca\x82\xf0\x20"
                    "\x33\x32\x42\x69\x74\x73\x20\x82\xc5\x8f\x89\x8a\xfa\x89\xbb\x82\xb5"
                    "\x82\xdc\x82\xb5\x82\xbd\r\n");
            }
            else if (g_Supervisor.config.colorMode16bit == GAME_COLOR_MODE_32_BIT)
            {
                presentationParameters.BackBufferFormat = D3DFMT_X8R8G8B8;
            }
            else
            {
                presentationParameters.BackBufferFormat = D3DFMT_R5G6B5;
            }
        }
        if (g_GameWindow.startupPathDiffersFromExecutable)
            g_Supervisor.disableVsync = TRUE;

        if (!g_Supervisor.disableVsync)
        {
            presentationParameters.FullScreen_RefreshRateInHz = GAME_REFRESH_RATE_HZ;
            presentationParameters.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_ONE;
            g_GameErrorContext.Log(
                "\x83\x8a\x83\x74\x83\x8c\x83\x62\x83\x56\x83\x85\x83\x8c\x81\x5b\x83\x67"
                "\x82\xf0\x36\x30\x48\x7a\x82\xc9\x95\xcf\x8d\x58\x82\xf0\x8e\x8e\x82\xdd"
                "\x82\xdc\x82\xb7\r\n");
            if (g_Supervisor.config.frameskipConfig == 0)
                presentationParameters.SwapEffect = D3DSWAPEFFECT_FLIP;
            else
                presentationParameters.SwapEffect = D3DSWAPEFFECT_COPY_VSYNC;
        }
        else
        {
            presentationParameters.FullScreen_RefreshRateInHz = D3D8_DEFAULT_FULLSCREEN_REFRESH_RATE;
            presentationParameters.SwapEffect = D3DSWAPEFFECT_COPY;
            presentationParameters.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
            g_GameErrorContext.Log(
                "\x56\x53\x79\x6e\x63\x94\xf1\x93\xaf\x8a\xfa\x89\xc2\x94\x5c\x82\xa9\x82\xc7"
                "\x82\xa4\x82\xa9\x82\xf0\x8e\x8e\x82\xdd\x82\xdc\x82\xb7\r\n");
        }
    }
    else
    {
        presentationParameters.BackBufferFormat = mode.Format;
        presentationParameters.SwapEffect = D3DSWAPEFFECT_COPY;
        presentationParameters.Windowed = TRUE;
    }

    presentationParameters.BackBufferWidth = GAME_SCREEN_WIDTH;
    presentationParameters.BackBufferHeight = GAME_SCREEN_HEIGHT;
    presentationParameters.EnableAutoDepthStencil = TRUE;
    presentationParameters.AutoDepthStencilFormat = D3DFMT_D16;
    presentationParameters.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    g_Supervisor.flags.lockableBackbuffer = true;
    g_Supervisor.couldSetRefreshRate = TRUE;
    refreshRateRejected = FALSE;

    for (;;)
    {
        if (g_Supervisor.config.options.useReferenceRasterizer)
            goto referenceRasterizer;

        if (g_Supervisor.d3dInterface->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, g_GameWindow.window,
                                                    D3DCREATE_HARDWARE_VERTEXPROCESSING, &presentationParameters,
                                                    &g_Supervisor.d3dDevice) < 0)
        {
            if (refreshRateRejected)
                g_GameErrorContext.Log(
                    "\x54\x26\x4c\x20\x48\x41\x4c\x20\x82\xcd\x8e\x67\x97\x70\x82\xc5\x82\xab"
                    "\x82\xc8\x82\xa2\x82\xe6\x82\xa4\x82\xc5\x82\xb7\r\n");

            if (g_Supervisor.d3dInterface->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, g_GameWindow.window,
                                                        D3DCREATE_SOFTWARE_VERTEXPROCESSING, &presentationParameters,
                                                        &g_Supervisor.d3dDevice) < 0)
            {
                if (refreshRateRejected)
                    g_GameErrorContext.Log(
                        "\x48\x41\x4c\x20\x82\xe0\x8e\x67\x97\x70\x82\xc5\x82\xab\x82\xc8\x82\xa2"
                        "\x82\xe6\x82\xa4\x82\xc5\x82\xb7\r\n");

            referenceRasterizer:
                if (g_Supervisor.d3dInterface->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_REF, g_GameWindow.window,
                                                            D3DCREATE_SOFTWARE_VERTEXPROCESSING, &presentationParameters,
                                                            &g_Supervisor.d3dDevice) < 0)
                {
                    if (!g_Supervisor.disableVsync)
                    {
                        g_GameErrorContext.Log(
                            "\x83\x8a\x83\x74\x83\x8c\x83\x62\x83\x56\x83\x85\x83\x8c\x81\x5b\x83\x67"
                            "\x82\xaa\x95\xcf\x8d\x58\x82\xc5\x82\xab\x82\xdc\x82\xb9\x82\xf1\r\n");
                        presentationParameters.FullScreen_RefreshRateInHz = D3D8_DEFAULT_FULLSCREEN_REFRESH_RATE;
                        g_Supervisor.couldSetRefreshRate = FALSE;
                        refreshRateRejected = TRUE;
                        continue;
                    }

                    if (presentationParameters.FullScreen_PresentationInterval == D3DPRESENT_INTERVAL_IMMEDIATE)
                    {
                        g_GameErrorContext.Log(
                            "\x94\xf1\x93\xaf\x8a\xfa\x8d\x58\x90\x56\x82\xe0\x8d\x73\x82\xa6\x82\xdc\x82\xb9"
                            "\x82\xf1\x81\x42\x88\xea\x94\xd4\x89\x98\x82\xa2\x83\x82\x81\x5b\x83\x68\x82\xc9"
                            "\x95\xcf\x8d\x58\x82\xb5\x82\xdc\x82\xb7\r\n");
                        presentationParameters.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_ONE;
                        presentationParameters.SwapEffect = D3DSWAPEFFECT_COPY;
                        continue;
                    }
                    else
                    {
                        g_GameErrorContext.Fatal(
                            "\x44\x69\x72\x65\x63\x74\x33\x44\x20\x82\xcc\x8f\x89\x8a\xfa\x89\xbb\x82\xc9"
                            "\x8e\xb8\x94\x73\x81\x41\x82\xb1\x82\xea\x82\xc5\x82\xcd\x83\x51\x81\x5b\x83"
                            "\x80\x82\xcd\x8f\x6f\x97\x88\x82\xdc\x82\xb9\x82\xf1\r\n");
                        if (g_Supervisor.d3dInterface != NULL)
                        {
                            g_Supervisor.d3dInterface->Release();
                            g_Supervisor.d3dInterface = NULL;
                        }
                        return TRUE;
                    }
                }
                else
                {
                    g_GameErrorContext.Log(
                        "\x52\x45\x46\x20\x82\xc5\x93\xae\x8d\xec\x82\xb5\x82\xdc\x82\xb7\x82\xaa"
                        "\x81\x41\x8f\x64\x82\xb7\x82\xac\x82\xc4\x8b\xb0\x82\xe7\x82\xad\x83\x51"
                        "\x81\x5b\x83\x80\x82\xc9\x82\xc8\x82\xe8\x82\xdc\x82\xb9\x82\xf1\x2e\x2e"
                        "\x2e\r\n");
                    g_Supervisor.flags.usingHardwareTL = false;
                    usingHal = FALSE;
                }
            }
            else
            {
                g_GameErrorContext.Log(
                    "\x48\x41\x4c\x20\x82\xc5\x93\xae\x8d\xec\x82\xb5\x82\xdc\x82\xb7\r\n");
                g_Supervisor.flags.usingHardwareTL = false;
            }
        }
        else
        {
            g_GameErrorContext.Log(
                "\x54\x26\x4c\x20\x48\x41\x4c\x20\x82\xc5\x93\xae\x8d\xec\x82\xb5\x82\xdc"
                "\x81\x60\x82\xb7\r\n");
            g_Supervisor.flags.usingHardwareTL = true;
        }
        break;
    }

    memcpy(&g_Supervisor.presentParameters, &presentationParameters, sizeof(presentationParameters));
    viewportHalfWidth = (f32)GAME_SCREEN_WIDTH / 2.0f;
    centerY = (f32)GAME_SCREEN_HEIGHT / 2.0f;
    screenAspect = 4.0f / 3.0f;
    viewAngle = D3DX_PI / 6.0f;
    cameraZ = centerY / (f32)tan(viewAngle / 2.0f);

    // Bind the const inputs for this call without changing the three argument temporaries.
    D3DXMatrixLookAtLH(
        &g_Supervisor.viewMatrix,
        &static_cast<const D3DXVECTOR3 &>(D3DXVECTOR3(viewportHalfWidth, -centerY, -cameraZ)),
        &static_cast<const D3DXVECTOR3 &>(D3DXVECTOR3(viewportHalfWidth, -centerY, 0.0f)),
        &static_cast<const D3DXVECTOR3 &>(D3DXVECTOR3(0.0f, 1.0f, 0.0f)));
    D3DXMatrixPerspectiveFovLH(&g_Supervisor.projectionMatrix, viewAngle, screenAspect,
                               GAME_CAMERA_NEAR_PLANE, GAME_CAMERA_FAR_PLANE);
    g_Supervisor.d3dDevice->SetTransform(D3DTS_VIEW, &g_Supervisor.viewMatrix);
    g_Supervisor.d3dDevice->SetTransform(D3DTS_PROJECTION, &g_Supervisor.projectionMatrix);
    g_Supervisor.d3dDevice->GetViewport(&g_Supervisor.viewport);
    g_Supervisor.d3dDevice->GetDeviceCaps(&g_Supervisor.d3dCaps);

    if ((g_Supervisor.d3dCaps.TextureOpCaps & D3DTEXOPCAPS_ADD) == 0)
        g_GameErrorContext.Log(
            "\x44\x33\x44\x54\x45\x58\x4f\x50\x43\x41\x50\x53\x5f\x41\x44\x44\x20\x82\xf0"
            "\x83\x54\x83\x7c\x81\x5b\x83\x67\x82\xb5\x82\xc4\x82\xa2\x82\xdc\x82\xb9\x82\xf1"
            "\x81\x41\x90\x46\x89\xc1\x8e\x5a\x83\x47\x83\x7e\x83\x85\x83\x8c\x81\x5b\x83\x67"
            "\x83\x82\x81\x5b\x83\x68\x82\xc5\x93\xae\x8d\xec\x82\xb5\x82\xdc\x82\xb7\r\n");

    if (g_Supervisor.d3dCaps.MaxTextureWidth <= GAME_SMALL_TEXTURE_WIDTH)
        g_GameErrorContext.Log(
            "\x35\x31\x32\x20\x88\xc8\x8f\xe3\x82\xcc\x83\x65\x83\x4e\x83\x58\x83\x60\x83\x83"
            "\x82\xf0\x83\x54\x83\x7c\x81\x5b\x83\x67\x82\xb5\x82\xc4\x82\xa2\x82\xdc\x82\xb9"
            "\x82\xf1\x81\x42\x96\x77\x82\xc7\x82\xcc\x8a\x47\x82\xaa\x83\x7b\x83\x50\x82\xc4"
            "\x95\x5c\x8e\xa6\x82\xb3\x82\xea\x82\xdc\x82\xb7\x81\x42\r\n");

    if (!g_Supervisor.config.options.force16BitTextures && usingHal)
    {
        if (g_Supervisor.d3dInterface->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL,
                                                        presentationParameters.BackBufferFormat, 0, D3DRTYPE_TEXTURE,
                                                        D3DFMT_A8R8G8B8) == D3D_OK)
        {
            g_Supervisor.flags.using32BitGraphics = true;
        }
        else
        {
            g_Supervisor.flags.using32BitGraphics = false;
            g_Supervisor.config.options.force16BitTextures = true;
            g_GameErrorContext.Log(
                "\x44\x33\x44\x46\x4d\x54\x5f\x41\x38\x52\x38\x47\x38\x42\x38\x20\x82\xf0\x83"
                "\x54\x83\x7c\x81\x5b\x83\x67\x82\xb5\x82\xc4\x82\xa2\x82\xdc\x82\xb9\x82\xf1"
                "\x81\x41\x8c\xb8\x90\x46\x83\x82\x81\x5b\x83\x68\x82\xc5\x93\xae\x8d\xec\x82"
                "\xb5\x82\xdc\x82\xb7\r\n");
        }
    }

    ResetRenderState();
    ScreenEffect::SetViewport(COLOR_BLACK);
    g_GameWindow.windowIsClosing = FALSE;
    g_Supervisor.lastFrameTime = 0;
    return FALSE;
}

#pragma var_order(fogValue, fogDensity)
void GameWindow::ResetRenderState()
{
    f32 fogDensity;
    f32 fogValue;

    g_Supervisor.d3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_ALPHAREF, GAME_ALPHA_TEST_REFERENCE);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);

    if (g_Supervisor.config.options.disableFog == 0)
        g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGENABLE, TRUE);
    else
        g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);

    fogDensity = 1.0f;
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGDENSITY, *(u32 *)&fogDensity);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGCOLOR, COLOR_LIGHT_GREY);

    fogValue = GAME_FOG_START;
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGSTART, *(u32 *)&fogValue);
    fogValue = GAME_FOG_END;
    g_Supervisor.d3dDevice->SetRenderState(D3DRS_FOGEND, *(u32 *)&fogValue);

    if (g_Supervisor.d3dCaps.RasterCaps | D3DPRASTERCAPS_ANTIALIASEDGES)
        g_Supervisor.d3dDevice->SetRenderState(D3DRS_EDGEANTIALIAS, FALSE);

    g_Supervisor.d3dDevice->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
    g_Supervisor.d3dDevice->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);

    if (g_AnmManager != NULL)
    {
        g_AnmManager->InvalidateBlendMode();
        g_AnmManager->ClearColorOp();
        g_AnmManager->InvalidateDrawPath();
        g_AnmManager->ClearTexture();
        g_AnmManager->ClearCameraSettings();
    }
}

#pragma var_order(moduleFilenameBuffer, startInfo, consoleTitle, extension)
i32 GameWindow::CheckForRunningGameInstance(HINSTANCE hInstance)
{
    char consoleTitle[MAX_PATH + 1];
    char *extension;
    char moduleFilenameBuffer[MAX_PATH + 1];
    STARTUPINFOA startInfo;

    g_ExclusiveMutex = CreateMutexA(NULL, TRUE, "Touhou 08 App");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        g_GameErrorContext.Fatal(
            "\x93\xf1\x82\xc2\x82\xcd\x8b\x4e\x93\xae\x82\xc5\x82\xab\x82\xdc\x82\xb9\x82\xf1\r\n");
        return ZUN_ERROR;
    }

    startInfo.cb = sizeof(startInfo);
    memset(&startInfo.lpReserved, 0, sizeof(startInfo) - sizeof(startInfo.cb));
    GetModuleFileNameA(NULL, moduleFilenameBuffer, sizeof(moduleFilenameBuffer));
    GetConsoleTitleA(consoleTitle, sizeof(consoleTitle));
    GetStartupInfoA(&startInfo);

    if (startInfo.lpTitle != NULL)
    {
        extension = strrchr(startInfo.lpTitle, '.');
        if (FileSystem::CheckIfFileAlreadyExists(startInfo.lpTitle) && extension != NULL)
        {
            if (_stricmp(extension, ".lnk") == 0)
            {
                do
                {
                    ResolveShortcut(startInfo.lpTitle, consoleTitle, MAX_PATH);
                    extension = strrchr(consoleTitle, '.');
                } while (_stricmp(extension, ".lnk") == 0);
            }
            else
            {
                strcpy(consoleTitle, startInfo.lpTitle);
            }

            if (strcmp(moduleFilenameBuffer, consoleTitle) != 0)
                g_GameWindow.startupPathDiffersFromExecutable = true;
        }
        g_Supervisor.flags.dummyMidiTimerEnabled = false;
    }
    else
    {
        g_Supervisor.flags.dummyMidiTimerEnabled = true;
    }

    if (g_ExclusiveMutex == NULL)
        return ZUN_ERROR;
    return ZUN_SUCCESS;
}

#pragma var_order(resolveResult, succeeded, shellLink, persistFile, unicodePath, searchData)
i32 GameWindow::ResolveShortcut(char *shortcutPath, char *destination, i32 destinationSize)
{
    HRESULT resolveResult;
    IPersistFile *persistFile;
    IShellLinkA *shellLink;
    i32 succeeded;
    WIN32_FIND_DATAA searchData;
    LPWSTR unicodePath;

    if (destination == NULL)
        return FALSE;

    succeeded = FALSE;
    CoInitialize(NULL);
    resolveResult = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkA,
                                     (LPVOID *)&shellLink);
    if (SUCCEEDED(resolveResult))
    {
        resolveResult = shellLink->QueryInterface(IID_IPersistFile, (void **)&persistFile);
        if (SUCCEEDED(resolveResult))
        {
            unicodePath = new WCHAR[destinationSize];
            if (SUCCEEDED(resolveResult))
            {
                MultiByteToWideChar(CP_ACP, 0, shortcutPath, -1, unicodePath, destinationSize);
                resolveResult = persistFile->Load(unicodePath, STGM_READ);
                if (SUCCEEDED(resolveResult))
                {
                    resolveResult = shellLink->GetPath(destination, destinationSize, &searchData, 0);
                    if (SUCCEEDED(resolveResult))
                        succeeded = TRUE;
                }
            }

            delete unicodePath;
            persistFile->Release();
        }
        shellLink->Release();
    }
    CoUninitialize();
    return succeeded;
}

void GameWindow::ActivateWindow(HWND hWnd)
{
    DWORD foregroundWinThread;
    u32 lockTimeout;
    DWORD touhouWinThread;

    foregroundWinThread = GetWindowThreadProcessId(GetForegroundWindow(), NULL);
    touhouWinThread = GetWindowThreadProcessId(hWnd, NULL);
    AttachThreadInput(touhouWinThread, foregroundWinThread, TRUE);
    SystemParametersInfoA(SPI_GETFOREGROUNDLOCKTIMEOUT, 0, &lockTimeout, 0);
    SystemParametersInfoA(SPI_SETFOREGROUNDLOCKTIMEOUT, 0, NULL, 0);
    SetActiveWindow(hWnd);
    SystemParametersInfoA(SPI_SETFOREGROUNDLOCKTIMEOUT, 0, &lockTimeout, 0);
    AttachThreadInput(touhouWinThread, foregroundWinThread, FALSE);
}

// These values are private to RegisterChain and the first scene update.
// The sentinel request forces the first update without publishing a live state.
enum SupervisorSceneBootstrap
{
    SUPERVISOR_SCENE_BOOTSTRAP = 0,
    SUPERVISOR_SCENE_BOOTSTRAP_REQUEST = -1,
};

#pragma var_order(elem, registerResult, owner)
i32 Supervisor::RegisterChain()
{
    Supervisor *owner = &g_Supervisor;

    owner->activeSceneState = SUPERVISOR_SCENE_BOOTSTRAP;
    owner->requestedSceneState = SUPERVISOR_SCENE_BOOTSTRAP_REQUEST;
    owner->calcCount = 0;

    ChainElem *elem = g_Chain.CreateElem(Supervisor::OnUpdate);
    elem->arg = owner;
    elem->addedCallback = Supervisor::AddedCallback;
    elem->deletedCallback = Supervisor::DeletedCallback;

    i32 registerResult = g_Chain.AddToCalcChain(elem, CHAIN_CALC_SUPERVISOR);
    if (registerResult != ZUN_SUCCESS)
        return registerResult;

    elem = g_Chain.CreateElem(Supervisor::OnDraw2);
    elem->arg = owner;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_SUPERVISOR);

    elem = g_Chain.CreateElem(Supervisor::DrawFpsCounter);
    elem->arg = owner;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_FPS_COUNTER);

    elem = g_Chain.CreateElem(Supervisor::FinalizeFrame);
    elem->arg = owner;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_FINALIZE_FRAME);
    return 0;
}

#include "SupervisorOnUpdate.inl"

#include "SupervisorDrawCallbacks.inl"

// FUNCTION: TH095 0x00424720.
#include "SupervisorCalculateFps.inl"

// FUNCTION: TH095 0x00423840.
#include "SupervisorFinalizeFrame.inl"

// FUNCTION: TH095 0x004238E0.
#include "SupervisorInitializeInput.inl"

// FUNCTION: TH095 0x00423960.
#include "SupervisorSetupDInput.inl"

// FUNCTION: TH095 0x00423C20.
#include "SupervisorEnumGameControllers.inl"

// FUNCTION: TH095 0x00423C70.
#include "SupervisorControllerCallback.inl"

// FUNCTION: TH095 0x00423CE0.
void Supervisor::StartInputWorker()
{
    g_SupervisorInputWorker.Start(
        Supervisor::InitializeInput,
        &g_Supervisor);
}

#include "SupervisorSceneState.inl"

#include "SupervisorAddedCallback.inl"

#include "SupervisorStartup.inl"

#include "SupervisorDeletedCallback.inl"

#include "SupervisorScreenshotWorker.inl"

// Screenshots are bottom-up 24-bit bitmaps of the whole window.
enum
{
    SCREENSHOT_WIDTH = GAME_SCREEN_WIDTH,
    SCREENSHOT_HEIGHT = GAME_SCREEN_HEIGHT,
    // The locked back buffer is 32-bit; the alpha byte is dropped.
    SCREENSHOT_SOURCE_PIXEL_BYTES = 4,
    SCREENSHOT_OUTPUT_PIXEL_BYTES = 3,
    SCREENSHOT_ROW_BYTES = SCREENSHOT_WIDTH * SCREENSHOT_OUTPUT_PIXEL_BYTES,
    SCREENSHOT_PIXEL_BYTES = SCREENSHOT_ROW_BYTES * SCREENSHOT_HEIGHT,
};

// FUNCTION: TH095 0x00424980.
void __fastcall Supervisor::ScreenshotThread(void *unused)
{
    void *infoHeader;
    void *pixels;

    FileSystem::OpenWriteFile(g_Supervisor.screenshotPath);
    FileSystem::WriteToOpenFile(&g_Supervisor.screenshotFileHeader,
                                sizeof(g_Supervisor.screenshotFileHeader));
    FileSystem::WriteToOpenFile(g_Supervisor.screenshotInfoHeader,
                                sizeof(BITMAPINFOHEADER));
    FileSystem::WriteToOpenFile(g_Supervisor.screenshotPixels, SCREENSHOT_PIXEL_BYTES);
    FileSystem::CloseWriteFile();
    infoHeader = g_Supervisor.screenshotInfoHeader;
    free(infoHeader);
    pixels = g_Supervisor.screenshotPixels;
    free(pixels);
    ClearScreenshotWorkerToken();
}

// FUNCTION: TH095 0x00424A00.
i32 Supervisor::TakeScreenshot(char *path)
{
    i32 bufferSize;
    D3DLOCKED_RECT lockedRect;
    i32 destinationRow;
    i32 x;
    i32 y;
    u8 *dst;
    u8 *sourcePixel;
    i32 widthBytes;
    IDirect3DSurface8 *frameBuffer;


    while (ReadScreenshotWorkerToken(this) != 0)
        Sleep(10);

    frameBuffer = NULL;
    utils::DebugPrint("SnapShot! %s\n", path);
    this->d3dDevice->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &frameBuffer);

    memset(&this->screenshotFileHeader, 0,
           sizeof(this->screenshotFileHeader));
    this->screenshotFileHeader.type = *(u16 *)"BM";
    this->screenshotFileHeader.offBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    this->screenshotFileHeader.size = this->screenshotFileHeader.offBits;
    strcpy(this->screenshotPath, path);

    switch (this->presentParameters.BackBufferFormat)
    {
    case D3DFMT_R5G6B5:
        utils::DebugPrint(
            "16bit \x82\xcd\x8e\xe6\x82\xe8\x8d\x9e\x82\xdf\x82\xc8\x82\xa2\r\n");
        g_GameErrorContext.Log(
            "16bit \x82\xcd\x8e\xe6\x82\xe8\x8d\x9e\x82\xdf\x82\xc8\x82\xa2\r\n");
        goto cleanup;

    case D3DFMT_X8R8G8B8:
        bufferSize = sizeof(BITMAPINFO);
        this->screenshotInfoHeader =
            (BITMAPINFOHEADER *)malloc(bufferSize);
        if (this->screenshotInfoHeader == NULL)
        {
            g_GameErrorContext.Log(
                "snapShotScreen : \x8a\x6d\x95\xdb\x82\xb5\x82\xad\x82\xe8\r\n");
            goto cleanup;
        }
        memset(this->screenshotInfoHeader, 0, sizeof(BITMAPINFO));

        widthBytes = SCREENSHOT_ROW_BYTES;
        this->screenshotPixels = (u8 *)malloc(widthBytes * SCREENSHOT_HEIGHT);
        if (this->screenshotPixels == NULL)
        {
            g_GameErrorContext.Log(
                "snapShotScreen : \x8a\x6d\x95\xdb\x82\xb5\x82\xad\x82\xe8\r\n");
            goto cleanup;
        }

        this->screenshotFileHeader.size += widthBytes * SCREENSHOT_HEIGHT;
        this->screenshotInfoHeader->biBitCount = SCREENSHOT_OUTPUT_PIXEL_BYTES * 8;
        this->screenshotInfoHeader->biSize = sizeof(BITMAPINFOHEADER);
        this->screenshotInfoHeader->biWidth = SCREENSHOT_WIDTH;
        this->screenshotInfoHeader->biHeight = SCREENSHOT_HEIGHT;
        this->screenshotInfoHeader->biPlanes = 1;
        this->screenshotInfoHeader->biCompression = BI_RGB;

        frameBuffer->LockRect(&lockedRect, NULL, 0);
        destinationRow = 0;
        for (y = SCREENSHOT_HEIGHT - 1; y > -1; y--, destinationRow++)
        {
            dst = this->screenshotPixels + widthBytes * destinationRow;
            sourcePixel = (u8 *)lockedRect.pBits + lockedRect.Pitch * y;
            for (x = 0; x < SCREENSHOT_WIDTH; x++)
            {
                *(u16 *)dst = *(u16 *)sourcePixel;
                dst[2] = sourcePixel[2];
                sourcePixel += SCREENSHOT_SOURCE_PIXEL_BYTES;
                dst += SCREENSHOT_OUTPUT_PIXEL_BYTES;
            }
        }
        frameBuffer->UnlockRect();
        BeginScreenshotWorker();
        goto cleanup;

    default:
        g_GameErrorContext.Log("error ? .\\mother.cpp\r\n");
        return 1;
    }

cleanup:
    if (frameBuffer != NULL)
    {
        frameBuffer->Release();
        frameBuffer = NULL;
    }
    return 0;
}
#undef ReadScreenshotWorkerToken
#undef ClearScreenshotWorkerToken

void Supervisor::InitializeCriticalSections()
{
    for (u32 i = 0; i < SUPERVISOR_LOCK_COUNT; i++)
        InitializeCriticalSection(&this->criticalSections[i]);
}

void Supervisor::DeleteCriticalSections()
{
    for (u32 i = 0; i < SUPERVISOR_LOCK_COUNT; i++)
        DeleteCriticalSection(&this->criticalSections[i]);
}

void GameConfiguration::Initialize()
{
    memset(this, 0, sizeof(GameConfiguration));
    this->colorMode16bit = GAME_COLOR_MODE_32_BIT;
    this->version = GAME_CONFIG_VERSION;
    this->padXAxis = GAME_CONFIG_DEFAULT_PAD_AXIS;
    this->padYAxis = GAME_CONFIG_DEFAULT_PAD_AXIS;
    this->musicMode = GAME_MUSIC_MODE_WAV;
    this->playSounds = 1;
    this->windowed = 0;
    this->frameskipConfig = 0;
    this->controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_JOYSTICK] =
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_PRIMARY].joystickMapping;
    this->controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_VIRTUAL_KEY] =
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_PRIMARY].virtualKeyMapping;
    this->controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_SCAN_CODE] =
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_PRIMARY].directInputScanCodeMapping;
    this->controllerMapping.bindings[GAME_CONFIG_BINDING_SECONDARY_JOYSTICK] =
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_SECONDARY].joystickMapping;
    this->controllerMapping.bindings[GAME_CONFIG_BINDING_SECONDARY_VIRTUAL_KEY] =
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_SECONDARY].virtualKeyMapping;
    this->controllerMapping.bindings[GAME_CONFIG_BINDING_SECONDARY_SCAN_CODE] =
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_SECONDARY].directInputScanCodeMapping;
    this->effectQuality = GAME_CONFIG_DEFAULT_EFFECT_QUALITY;
    this->musicVolume = GAME_CONFIG_DEFAULT_MUSIC_VOLUME;
    this->sfxVolume = GAME_CONFIG_DEFAULT_SFX_VOLUME;
    this->controllerAssignments[CONTROLLER_INPUT_SLOT_PRIMARY] = GAME_CONFIG_CONTROLLER_DEVICE_0;
    this->controllerAssignments[CONTROLLER_INPUT_SLOT_SECONDARY] = GAME_CONFIG_CONTROLLER_DEVICE_1;
    this->controllerAssignments[CONTROLLER_INPUT_SLOT_COMBINED] = GAME_CONFIG_CONTROLLER_NO_DEVICE;
}

#pragma var_order(fileSize, configFileBuffer, bgmHandle, bytesRead, header)
i32 Supervisor::LoadConfig(char *configFile)
{
    i32 header[4];
    HANDLE bgmHandle;
    DWORD bytesRead;
    u8 *configFileBuffer;
    i32 fileSize;

    g_Supervisor.config.Initialize();
    configFileBuffer = FileSystem::OpenFile(configFile, &fileSize, FileSystem::FILE_OPEN_DISK_PATH);
    if (configFileBuffer == NULL)
    {
        g_GameErrorContext.Log(
            "\x83\x52\x83\x93\x83\x74\x83\x42\x83\x4f\x83\x66\x81\x5b\x83\x5e\x82\xaa"
            "\x8c\xa9\x82\xc2\x82\xa9\x82\xe7\x82\xc8\x82\xa2\x82\xcc\x82\xc5\x8f\x89"
            "\x8a\xfa\x89\xbb\x82\xb5\x82\xdc\x82\xb5\x82\xbd\x0d\x0a");
    SET_DEFAULT:
        g_Supervisor.config.Initialize();
        bgmHandle = CreateFileA("./thbgm.dat", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (bgmHandle != INVALID_HANDLE_VALUE)
        {
            ReadFile(bgmHandle, header, sizeof(header), &bytesRead, NULL);
            CloseHandle(bgmHandle);
            g_Supervisor.config.musicMode = GAME_MUSIC_MODE_WAV;
        }
        else
        {
            g_Supervisor.config.musicMode = GAME_MUSIC_MODE_MIDI;
            utils::DebugPrint(
                "\x77\x61\x76\x65\x20\x83\x66\x81\x5b\x83\x5e\x82\xaa\x96\xb3\x82\xa2"
                "\x82\xcc\x82\xc5\x81\x41\x6d\x69\x64\x69\x20\x82\xc9\x82\xb5\x82\xdc"
                "\x82\xb7\x0d\x0a");
        }
    }
    else
    {
        g_Supervisor.config = *(GameConfiguration *)configFileBuffer;
        free(configFileBuffer);
        if (g_Supervisor.config.colorMode16bit >= GAME_COLOR_MODE_COUNT || g_Supervisor.config.musicMode >= GAME_MUSIC_MODE_COUNT ||
            g_Supervisor.config.playSounds >= GAME_CONFIG_TOGGLE_LIMIT ||
            g_Supervisor.config.windowed >= GAME_CONFIG_TOGGLE_LIMIT ||
            g_Supervisor.config.frameskipConfig >= GAME_CONFIG_FRAME_SKIP_LIMIT ||
            g_Supervisor.config.effectQuality >= GAME_CONFIG_EFFECT_QUALITY_LIMIT ||
            g_Supervisor.config.version != GAME_CONFIG_VERSION || fileSize != sizeof(GameConfiguration))
        {
            g_GameErrorContext.Log(
                "\x83\x52\x83\x93\x83\x74\x83\x42\x83\x4f\x83\x66\x81\x5b\x83\x5e\x82\xaa"
                "\x88\xd9\x8f\xed\x82\xc5\x82\xb5\x82\xbd\x82\xcc\x82\xc5\x8d\xc4\x8f\x89"
                "\x8a\xfa\x89\xbb\x82\xb5\x82\xdc\x82\xb5\x82\xbd\x0d\x0a");
            goto SET_DEFAULT;
        }
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_PRIMARY].joystickMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_JOYSTICK];
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_PRIMARY].virtualKeyMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_VIRTUAL_KEY];
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_PRIMARY].directInputScanCodeMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_PRIMARY_SCAN_CODE];
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_SECONDARY].joystickMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_SECONDARY_JOYSTICK];
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_SECONDARY].virtualKeyMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_SECONDARY_VIRTUAL_KEY];
        g_ControllerInputSlots[CONTROLLER_INPUT_SLOT_SECONDARY].directInputScanCodeMapping =
            g_Supervisor.config.controllerMapping.bindings[GAME_CONFIG_BINDING_SECONDARY_SCAN_CODE];
    }

    this->disableVsync = 0;
    if (this->config.options.disableFog)
        g_GameErrorContext.Log(
            "\x83\x74\x83\x48\x83\x4f\x82\xcc\x8e\x67\x97\x70\x82\xf0\x97\x7d\x90\xa7"
            "\x82\xb5\x82\xdc\x82\xb7\x0d\x0a");
    if (this->config.options.force16BitTextures)
        g_GameErrorContext.Log(
            "\x31\x36\x42\x69\x74\x20\x82\xcc\x83\x65\x83\x4e\x83\x58\x83\x60\x83\x83"
            "\x82\xcc\x8e\x67\x97\x70\x82\xf0\x8b\xad\x90\xa7\x82\xb5\x82\xdc\x82\xb7"
            "\x0d\x0a");
    if (this->config.windowed)
        g_GameErrorContext.Log(
            "\x83\x45\x83\x42\x83\x93\x83\x68\x83\x45\x83\x82\x81\x5b\x83\x68\x82\xc5"
            "\x8b\x4e\x93\xae\x82\xb5\x82\xdc\x82\xb7\x0d\x0a");
    if (this->config.options.useReferenceRasterizer)
        g_GameErrorContext.Log(
            "\x83\x8a\x83\x74\x83\x40\x83\x8c\x83\x93\x83\x58\x83\x89\x83\x58\x83\x5e"
            "\x83\x89\x83\x43\x83\x55\x82\xf0\x8b\xad\x90\xa7\x82\xb5\x82\xdc\x82\xb7"
            "\x0d\x0a");
    if (this->config.options.disableDirectInput)
        g_GameErrorContext.Log(
            "\x83\x70\x83\x62\x83\x68\x81\x41\x83\x4c\x81\x5b\x83\x7b\x81\x5b\x83\x68"
            "\x82\xcc\x93\xfc\x97\xcd\x82\xc9\x20\x44\x69\x72\x65\x63\x74\x49\x6e\x70"
            "\x75\x74\x20\x82\xf0\x8e\x67\x97\x70\x82\xb5\x82\xdc\x82\xb9\x82\xf1\x0d"
            "\x0a");
    if (this->config.options.preloadMusic)
        g_GameErrorContext.Log(
            "\x82\x61\x82\x66\x82\x6c\x82\xf0\x83\x81\x83\x82\x83\x8a\x82\xc9\x93\xc7"
            "\x82\xdd\x8d\x9e\x82\xdd\x82\xdc\x82\xb7\x0d\x0a");
    if (this->config.options.disableVsync)
    {
        g_GameErrorContext.Log(
            "\x90\x82\x92\xbc\x93\xaf\x8a\xfa\x82\xf0\x8e\xe6\x82\xe8\x82\xdc\x82\xb9"
            "\x82\xf1\x0d\x0a");
        g_Supervisor.disableVsync = 1;
    }
    if (this->config.options.disableTextBackgroundDetection)
        g_GameErrorContext.Log(
            "\x95\xb6\x8e\x9a\x95\x60\x89\xe6\x82\xcc\x8a\xc2\x8b\xab\x82\xf0\x8e\xa9"
            "\x93\xae\x8c\x9f\x8f\x6f\x82\xb5\x82\xdc\x82\xb9\x82\xf1\x0d\x0a");

    if (FileSystem::WriteDataToFile(configFile, &g_Supervisor.config, sizeof(GameConfiguration)) != ZUN_SUCCESS)
    {
        g_GameErrorContext.Fatal(
            "\x83\x74\x83\x40\x83\x43\x83\x8b\x82\xaa\x8f\x91\x82\xab\x8f\x6f\x82\xb9"
            "\x82\xdc\x82\xb9\x82\xf1\x20\x25\x73\x0d\x0a",
            configFile);
        g_GameErrorContext.Fatal(
            "\x83\x74\x83\x48\x83\x8b\x83\x5f\x82\xaa\x8f\x91\x8d\x9e\x82\xdd\x8b\xd6"
            "\x8e\x7e\x91\xae\x90\xab\x82\xc9\x82\xc8\x82\xc1\x82\xc4\x82\xa2\x82\xe9"
            "\x82\xa9\x81\x41\x83\x66\x83\x42\x83\x58\x83\x4e\x82\xaa\x82\xa2\x82\xc1"
            "\x82\xcf\x82\xa2\x82\xa2\x82\xc1\x82\xcf\x82\xa2\x82\xc9\x82\xc8\x82\xc1"
            "\x82\xc4\x82\xdc\x82\xb9\x82\xf1\x82\xa9\x81\x48\x0d\x0a");
        return ZUN_ERROR;
    }
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x004251F0.
i32 Supervisor::LoadMusic(i32 preloadSlot, const char *path)
{
    char wavPath[0x100];
    char *dot;


    if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_MIDI)
    {
        if (g_Supervisor.midiOutput != NULL)
            g_Supervisor.midiOutput->ReadFileData(preloadSlot, path);
        return 0;
    }
    else if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_WAV)
    {
        strcpy(wavPath, path);
        dot = strrchr(wavPath, '.');
        dot[1] = 'w';
        dot[2] = 'a';
        dot[3] = 'v';
        g_SoundPlayer.QueueCommand(SOUNDPLAYER_COMMAND_PRELOAD_BGM, preloadSlot, wavPath);
    }
    return 1;
}

// FUNCTION: TH095 0x004252F0.
i32 Supervisor::PlayMusic(i32 musicIndex, i32 unused)
{
    MidiOutput *midiOutput;

    if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_MIDI)
    {
        if (g_Supervisor.midiOutput != NULL)
        {
            midiOutput = g_Supervisor.midiOutput;
            midiOutput->StopPlayback();
            midiOutput->ParseFile(musicIndex);
            midiOutput->Play();
        }
        return 0;
    }
    else if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_WAV)
    {
        if (g_Supervisor.config.options.preloadMusic)
            g_SoundPlayer.QueueCommand(SOUNDPLAYER_COMMAND_RELEASE_BGM, 0, "dummy");
        g_SoundPlayer.QueueCommand(SOUNDPLAYER_COMMAND_LOAD_BGM, musicIndex, "dummy");
    }
    return 0;
}

// FUNCTION: TH095 0x00425390.
i32 Supervisor::StopAudio()
{
    if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_MIDI)
    {
        if (g_Supervisor.midiOutput != NULL)
            g_Supervisor.midiOutput->StopPlayback();
    }
    else if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_WAV)
    {
        if (g_Supervisor.config.options.preloadMusic)
            g_SoundPlayer.QueueCommand(SOUNDPLAYER_COMMAND_RELEASE_BGM, 0, "dummy");
        else
            g_SoundPlayer.QueueCommand(SOUNDPLAYER_COMMAND_STOP_BGM, 0, "dummy");
    }
    else
    {
        return ZUN_ERROR;
    }
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00425410.
i32 Supervisor::FadeOutMusic(f32 durationSeconds)
{
    f32 fadeTime;

    if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_MIDI)
    {
        if (g_Supervisor.midiOutput != NULL)
            g_Supervisor.midiOutput->SetFadeOut(
                (u32)(1000.0f * durationSeconds));
    }
    else if (g_Supervisor.config.musicMode == GAME_MUSIC_MODE_WAV)
    {
        if (g_AnmGameSpeed == 0.0f)
            fadeTime = durationSeconds;
        else if (g_AnmGameSpeed > 1.0f)
            fadeTime = durationSeconds;
        else
            fadeTime = durationSeconds / g_AnmGameSpeed;
        g_SoundPlayer.QueueCommand(SOUNDPLAYER_COMMAND_FADE_OUT, (i32)fadeTime, "");
    }
    else
    {
        return ZUN_ERROR;
    }
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x004254D0.
i32 Supervisor::EnableFog()
{
    if (this->fogState != SUPERVISOR_FOG_CACHE_ENABLED)
    {
        g_AnmManager->FlushVertexBuffer();
        this->fogState = SUPERVISOR_FOG_CACHE_ENABLED;
        return this->d3dDevice->SetRenderState(D3DRS_FOGENABLE, TRUE);
    }
    return 0;
}

// FUNCTION: TH095 0x00425520.
i32 Supervisor::DisableFog()
{
    if (this->fogState != SUPERVISOR_FOG_CACHE_DISABLED)
    {
        g_AnmManager->FlushVertexBuffer();
        this->fogState = SUPERVISOR_FOG_CACHE_DISABLED;
        return this->d3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    }
    return 0;
}

// FUNCTION: TH095 0x00425570.
void Supervisor::SetRenderState(D3DRENDERSTATETYPE state, i32 value)
{
    g_AnmManager->FlushVertexBuffer();
    this->d3dDevice->SetRenderState(state, value);
}

#include "SupervisorLoadingVms.inl"
