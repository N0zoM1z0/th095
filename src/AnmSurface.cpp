#include "Playfield.hpp"
#include "AnmManager.hpp"
#include "FileOpenSource.hpp"

#include <stdlib.h>

namespace th095
{

// Power-of-two height that covers the screen.
enum { ANM_SURFACE_TEXTURE_HEIGHT = 1024 };

// FUNCTION: TH095 0x004440F0.
i32 AnmManager::LoadSurface(i32 surfaceIndex, const char *path)
{
    u8 *data;
    i32 fileSize;
    IDirect3DSurface8 *surface;

    if (this->surfaces[surfaceIndex] != NULL)
    {
        this->ReleaseSurface(surfaceIndex);
    }

    if (this->deferredSurfaceData[surfaceIndex] == NULL)
    {
        data = FileSystem::OpenFile(path, &fileSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
        if (data == NULL)
        {
            g_GameErrorContext.Fatal(
                "%s\x82\xaa\x93\xc7\x82\xdd\x8d\x9e\x82\xdf\x82\xc8"
                "\x82\xa2\x82\xc5\x82\xb7\x81\x42\r\n",
                path);
            return ZUN_ERROR;
        }
    }
    else
    {
        data = this->deferredSurfaceData[surfaceIndex];
        fileSize = this->deferredSurfaceDataSizes[surfaceIndex];
        this->deferredSurfaceData[surfaceIndex] = NULL;
    }

    if (g_Supervisor.d3dDevice->CreateImageSurface(
            GAME_SCREEN_WIDTH, ANM_SURFACE_TEXTURE_HEIGHT, g_Supervisor.presentParameters.BackBufferFormat,
            &surface) != D3D_OK)
    {
        return ZUN_ERROR;
    }

    if (D3DXLoadSurfaceFromFileInMemory(
            surface, NULL, NULL, data, fileSize, NULL, 1, 0,
            &this->surfaceInfo[surfaceIndex]) != D3D_OK)
    {
        goto error;
    }

    if (g_Supervisor.d3dDevice->CreateRenderTarget(
            this->surfaceInfo[surfaceIndex].Width,
            this->surfaceInfo[surfaceIndex].Height,
            g_Supervisor.presentParameters.BackBufferFormat,
            D3DMULTISAMPLE_NONE, 1, &this->surfaces[surfaceIndex]) != D3D_OK)
    {
        if (g_Supervisor.d3dDevice->CreateImageSurface(
                this->surfaceInfo[surfaceIndex].Width,
                this->surfaceInfo[surfaceIndex].Height,
                g_Supervisor.presentParameters.BackBufferFormat,
                &this->surfaces[surfaceIndex]) != D3D_OK)
        {
            goto error;
        }
    }

    if (g_Supervisor.d3dDevice->CreateImageSurface(
            this->surfaceInfo[surfaceIndex].Width,
            this->surfaceInfo[surfaceIndex].Height,
            g_Supervisor.presentParameters.BackBufferFormat,
            &this->surfaceRestoreCopies[surfaceIndex]) != D3D_OK)
    {
        goto error;
    }

    if (D3DXLoadSurfaceFromSurface(
            this->surfaces[surfaceIndex], NULL, NULL, surface, NULL, NULL,
            D3DX_FILTER_NONE, 0) != D3D_OK)
    {
        goto error;
    }

    if (D3DXLoadSurfaceFromSurface(
            this->surfaceRestoreCopies[surfaceIndex], NULL, NULL, surface, NULL, NULL,
            D3DX_FILTER_NONE, 0) != D3D_OK)
    {
        goto error;
    }

    if (surface != NULL)
    {
        surface->Release();
        surface = NULL;
    }
    free(data);
    return ZUN_SUCCESS;

error:
    if (surface != NULL)
    {
        surface->Release();
        surface = NULL;
    }
    free(data);
    return ZUN_ERROR;
}

// FUNCTION: TH095 0x00444390.
void AnmManager::ReleaseSurface(i32 surfaceIndex)
{
    void *data;

    if (this->surfaces[surfaceIndex] != NULL)
    {
        this->surfaces[surfaceIndex]->Release();
        this->surfaces[surfaceIndex] = NULL;
    }
    if (this->surfaceRestoreCopies[surfaceIndex] != NULL)
    {
        this->surfaceRestoreCopies[surfaceIndex]->Release();
        this->surfaceRestoreCopies[surfaceIndex] = NULL;
    }
    if (this->deferredSurfaceData[surfaceIndex] != NULL)
    {
        data = this->deferredSurfaceData[surfaceIndex];
        free(data);
    }
    this->deferredSurfaceData[surfaceIndex] = NULL;
}

// FUNCTION: TH095 0x00444460.
void AnmManager::CopySurfaceToBackbuffer(
    i32 surfaceIndex, i32 left, i32 top, i32 x, i32 y)
{
    if (this->surfaceRestoreCopies[surfaceIndex] == NULL)
    {
        return;
    }

    IDirect3DSurface8 *destSurface;
    if (g_Supervisor.d3dDevice->GetBackBuffer(
            0, D3DBACKBUFFER_TYPE_MONO, &destSurface) != D3D_OK)
    {
        return;
    }

    if (this->surfaces[surfaceIndex] == NULL)
    {
        if (g_Supervisor.d3dDevice->CreateRenderTarget(
                this->surfaceInfo[surfaceIndex].Width,
                this->surfaceInfo[surfaceIndex].Height,
                g_Supervisor.presentParameters.BackBufferFormat,
                D3DMULTISAMPLE_NONE, TRUE,
                &this->surfaces[surfaceIndex]) != D3D_OK)
        {
            if (g_Supervisor.d3dDevice->CreateImageSurface(
                    this->surfaceInfo[surfaceIndex].Width,
                    this->surfaceInfo[surfaceIndex].Height,
                    g_Supervisor.presentParameters.BackBufferFormat,
                    &this->surfaces[surfaceIndex]) != D3D_OK)
            {
                destSurface->Release();
                return;
            }
        }

        if (D3DXLoadSurfaceFromSurface(
                this->surfaces[surfaceIndex], NULL, NULL,
                this->surfaceRestoreCopies[surfaceIndex], NULL, NULL,
                D3DX_FILTER_NONE, 0) != D3D_OK)
        {
            destSurface->Release();
            return;
        }
    }

    RECT sourceRect;
    POINT destPoint;
    sourceRect.left = left;
    sourceRect.top = top;
    sourceRect.right = this->surfaceInfo[surfaceIndex].Width;
    sourceRect.bottom = this->surfaceInfo[surfaceIndex].Height;
    destPoint.x = x;
    destPoint.y = y;
    g_Supervisor.d3dDevice->CopyRects(
        this->surfaces[surfaceIndex], &sourceRect, 1, destSurface, &destPoint);
    destSurface->Release();
}

// FUNCTION: TH095 0x00444620.
void AnmManager::CaptureToTexture(
    i32 anmIndex, i32 entryIndex, i32 srcX, i32 srcY, i32 srcW, i32 srcH,
    i32 dstX, i32 dstY, i32 dstW, i32 dstH)
{
    RECT destinationRect;
    IDirect3DSurface8 *backbuffer;
    IDirect3DSurface8 *destinationSurface;
    RECT sourceRect;

    if (this->slots[anmIndex].loaded.textures[entryIndex].texture == NULL)
    {
        return;
    }

    this->FlushVertexBuffer();

    if (g_Supervisor.d3dDevice->GetBackBuffer(
            0, D3DBACKBUFFER_TYPE_MONO, &backbuffer) != D3D_OK)
    {
        return;
    }

    if (this->slots[anmIndex].loaded.textures[entryIndex]
            .texture->GetSurfaceLevel(0, &destinationSurface) != D3D_OK)
    {
        backbuffer->Release();
        return;
    }

    sourceRect.left = srcX;
    sourceRect.top = srcY;
    sourceRect.right = srcX + srcW;
    sourceRect.bottom = srcY + srcH;
    destinationRect.left = dstX;
    destinationRect.top = dstY;
    destinationRect.right = dstX + dstW;
    destinationRect.bottom = dstY + dstH;

    if (D3DXLoadSurfaceFromSurface(
            destinationSurface, NULL, &destinationRect, backbuffer,
            NULL, &sourceRect, D3DX_FILTER_POINT, 0) != D3D_OK)
    {
        destinationSurface->Release();
        backbuffer->Release();
        return;
    }

    destinationSurface->Release();
    backbuffer->Release();
}

// FUNCTION: TH095 0x00444760.
void AnmManager::CaptureToSurface(
    i32 surfaceIndex, i32 srcX, i32 srcY, i32 srcW, i32 srcH, i32 dstX,
    i32 dstY, i32 dstW, i32 dstH)
{
    RECT destinationRect;
    IDirect3DSurface8 *backbuffer;
    RECT sourceRect;

    this->FlushVertexBuffer();

    if (this->surfaces[surfaceIndex] != NULL)
    {
        this->ReleaseSurface(surfaceIndex);
    }

    sourceRect.left = srcX;
    sourceRect.top = srcY;
    sourceRect.right = srcX + srcW;
    sourceRect.bottom = srcY + srcH;
    destinationRect.left = dstX;
    destinationRect.top = dstY;
    destinationRect.right = dstX + dstW;
    destinationRect.bottom = dstY + dstH;

    if (g_Supervisor.d3dDevice->GetBackBuffer(
            0, D3DBACKBUFFER_TYPE_MONO, &backbuffer) != D3D_OK)
    {
        return;
    }

    this->surfaceInfo[surfaceIndex].Width = dstW;
    this->surfaceInfo[surfaceIndex].Height = dstH;

    if (g_Supervisor.d3dDevice->CreateRenderTarget(
            this->surfaceInfo[surfaceIndex].Width,
            this->surfaceInfo[surfaceIndex].Height,
            g_Supervisor.presentParameters.BackBufferFormat,
            D3DMULTISAMPLE_NONE, TRUE,
            &this->surfaces[surfaceIndex]) != D3D_OK)
    {
        if (g_Supervisor.d3dDevice->CreateImageSurface(
                this->surfaceInfo[surfaceIndex].Width,
                this->surfaceInfo[surfaceIndex].Height,
                g_Supervisor.presentParameters.BackBufferFormat,
                &this->surfaces[surfaceIndex]) != D3D_OK)
        {
            goto out;
        }
    }

    if (g_Supervisor.d3dDevice->CreateImageSurface(
            this->surfaceInfo[surfaceIndex].Width,
            this->surfaceInfo[surfaceIndex].Height,
            g_Supervisor.presentParameters.BackBufferFormat,
            &this->surfaceRestoreCopies[surfaceIndex]) != D3D_OK)
    {
        goto out;
    }

    if (D3DXLoadSurfaceFromSurface(
            this->surfaces[surfaceIndex], NULL,
            &destinationRect, backbuffer, NULL, &sourceRect,
            D3DX_DEFAULT, 0) != D3D_OK)
    {
        goto out;
    }

    D3DXLoadSurfaceFromSurface(
        this->surfaceRestoreCopies[surfaceIndex], NULL, NULL,
        this->surfaces[surfaceIndex], NULL,
        NULL, D3DX_DEFAULT, 0);

out:
    if (backbuffer != NULL)
    {
        backbuffer->Release();
        backbuffer = NULL;
    }
}

} // namespace th095
