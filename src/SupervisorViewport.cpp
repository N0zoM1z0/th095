#include "SupervisorRuntime.hpp"
#include "AnmManager.hpp"
#include "SupervisorViewportConfiguration.hpp"
#include "ZunMath.hpp"
#include "Playfield.hpp"
#include <math.h>

namespace th095
{

// Camera distance of both default viewports, and the lens used to map the
// window onto screen pixels.
#define SUPERVISOR_CAMERA_DISTANCE 1000.0f
#define SUPERVISOR_DEFAULT_FIELD_OF_VIEW (ZUN_PI / 6.0f)
#define SUPERVISOR_SCREEN_FIELD_OF_VIEW (ZUN_PI / 10.0f)
#define SUPERVISOR_SCREEN_NEAR_PLANE 1.0f
#define SUPERVISOR_SCREEN_FAR_PLANE 10000.0f

// FUNCTION: TH095 0x00425CC0.
void Supervisor::InitializeViewports()
{

    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].cameraPosition =
        Float3(0.0f, 0.0f, SUPERVISOR_CAMERA_DISTANCE);
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].cameraLookAtOffset =
        Float3(0.0f, 0.0f, 0.0f);
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].cameraUp =
        Float3(0.0f, 1.0f, 0.0f);
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].fieldOfView = SUPERVISOR_DEFAULT_FIELD_OF_VIEW;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].viewport.X = 0;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].viewport.Y = 0;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].viewport.Width = GAME_SCREEN_WIDTH;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].viewport.Height = GAME_SCREEN_HEIGHT;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].viewport.MinZ = 0.0f;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].viewport.MaxZ = 1.0f;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].unknown0e4 = 1;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].cameraPositionOffset =
        Float3(0.0f, 0.0f, 0.0f);

    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].cameraPosition =
        Float3(0.0f, 0.0f, SUPERVISOR_CAMERA_DISTANCE);
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].cameraLookAtOffset =
        Float3(0.0f, 0.0f, 0.0f);
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].cameraUp =
        Float3(0.0f, 1.0f, 0.0f);
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].fieldOfView = SUPERVISOR_DEFAULT_FIELD_OF_VIEW;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].viewport.X = PLAYFIELD_SCREEN_LEFT;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].viewport.Y = PLAYFIELD_SCREEN_TOP;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].viewport.Width =
        PLAYFIELD_SCREEN_RIGHT - PLAYFIELD_SCREEN_LEFT;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].viewport.Height =
        PLAYFIELD_SCREEN_BOTTOM - PLAYFIELD_SCREEN_TOP;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].viewport.MinZ = 0.0f;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].viewport.MaxZ = 1.0f;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].unknown0e4 = 0;
    g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].cameraPositionOffset =
        Float3(0.0f, 0.0f, 0.0f);
}

// FUNCTION: TH095 0x00425910.
#pragma var_order(viewLength, halfHeight, middleWidth, viewAspect, fov, this)
void Supervisor::ApplyGameplayViewport(
    SupervisorViewportConfiguration *configuration)
{
    f32 fov;
    f32 viewAspect;
    f32 middleWidth;
    f32 halfHeight;
    f32 viewLength;

    if (g_AnmManager != NULL)
        g_AnmManager->FlushVertexBuffer();

    middleWidth = (f32)configuration->viewport.Width / 2.0f;
    halfHeight = (f32)configuration->viewport.Height / 2.0f;
    viewAspect = (f32)configuration->viewport.Width /
                  (f32)configuration->viewport.Height;
    fov = SUPERVISOR_SCREEN_FIELD_OF_VIEW;
    viewLength = halfHeight / (f32)tan(fov / 2.0f);

    D3DXMatrixLookAtLH(
        &configuration->viewMatrix,
        &static_cast<const D3DXVECTOR3 &>(
            D3DXVECTOR3(middleWidth, halfHeight, viewLength)),
        &static_cast<const D3DXVECTOR3 &>(
            D3DXVECTOR3(middleWidth, halfHeight, 0.0f)),
        &static_cast<const D3DXVECTOR3 &>(D3DXVECTOR3(0.0f, -1.0f, 0.0f)));
    D3DXMatrixPerspectiveFovLH(
        &configuration->projectionMatrix, fov, viewAspect,
        SUPERVISOR_SCREEN_NEAR_PLANE, SUPERVISOR_SCREEN_FAR_PLANE);
    g_Supervisor.d3dDevice->SetTransform(
        D3DTS_VIEW, &configuration->viewMatrix);
    g_Supervisor.d3dDevice->SetTransform(
        D3DTS_PROJECTION, &configuration->projectionMatrix);

    // Target 0x00425A72..0x00425A93 publishes x and y separately, reloading
    // the ANM owner for each store. VC7.1 emits those exact DWORD moves for
    // these typed scalar assignments; aggregate Float2 copying emits 387
    // instead of 396 bytes and one fewer owner relocation. Keep one shared
    // source in both profiles without the old integer alias casts.
    if (g_AnmManager != NULL)
    {
        g_AnmManager->screenShakeOffset.x = configuration->screenShakeOffset.x;
        g_AnmManager->screenShakeOffset.y = configuration->screenShakeOffset.y;
    }
}

// FUNCTION: TH095 0x00404B10.
void Supervisor::ConfigureGameplayViewport(i32 index)
{
    this->currentViewportConfiguration = &this->viewportConfigurations[index];
    this->ApplyGameplayViewport(this->currentViewportConfiguration);
    this->d3dDevice->SetViewport(&this->currentViewportConfiguration->viewport);
    this->currentViewportIndex = index;
}

} // namespace th095
