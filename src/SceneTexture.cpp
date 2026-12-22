#include "AnmManager.hpp"
#include "AnmTextureFormat.hpp"
#include "AnmWireFormat.hpp"
#include "PixelFormats.hpp"

#include <string.h>

namespace th095
{




void __fastcall AccumulateArgb8888Neighbor(u32 *sums, u8 *pixel,
                                           u32 *count)
{
    if (pixel[3] != 0)
    {
        sums[0] += pixel[2];
        sums[1] += pixel[1];
        sums[2] += pixel[0];
        *count = *count + 1;
    }
}

void __fastcall AccumulateArgb1555Neighbor(u32 *sums, PixelArgb1555 *pixel,
                                           u32 *count)
{
    if (pixel->alpha != 0)
    {
        sums[0] += pixel->red;
        sums[1] += pixel->green;
        sums[2] += pixel->blue;
        *count = *count + 1;
    }
}

void __fastcall AccumulateArgb4444Neighbor(u32 *sums, PixelArgb4444 *pixel,
                                           u32 *count)
{
    if (pixel->alpha != 0)
    {
        sums[0] += pixel->red;
        sums[1] += pixel->green;
        sums[2] += pixel->blue;
        *count = *count + 1;
    }
}

i32 __fastcall GetAnmFormat(i32 format)
{
    if (g_Supervisor.config.options.force16BitTextures)
    {
        if (g_TextureFormatD3D8Mapping[format] == D3DFMT_A8R8G8B8 ||
            g_TextureFormatD3D8Mapping[format] == D3DFMT_UNKNOWN)
        {
            format = ANM_TEXTURE_FORMAT_A4R4G4B4;
        }
        else if (g_TextureFormatD3D8Mapping[format] == D3DFMT_R8G8B8)
        {
            format = ANM_TEXTURE_FORMAT_R5G6B5;
        }
    }
    return format;
}


void AnmManager::ApplyTextureAlphaBleed(
    AnmTextureEntry *entry)
{
    D3DSURFACE_DESC description;
    D3DLOCKED_RECT locked;
    IDirect3DSurface8 *surface;

    surface = NULL;
    entry->texture->GetSurfaceLevel(0, &surface);
    surface->GetDesc(&description);
    surface->LockRect(&locked, NULL, 0);

    switch (description.Format)
    {
    case D3DFMT_UNKNOWN:
    case D3DFMT_A8R8G8B8:
    {
        u32 sums[3];
        u32 *pixelCursor;
        u32 neighbors;
        u32 x;
        u32 y;

        for (y = 0;
             y < description.Height;
             y++)
        {
            pixelCursor = reinterpret_cast<u32 *>(
                reinterpret_cast<u8 *>(locked.pBits) +
                locked.Pitch * y);
            for (x = 0;
                 x < description.Width;
                 x++)
            {
                if (reinterpret_cast<u8 *>(pixelCursor)[3] == 0)
                {
                    sums[2] = 0;
                    sums[1] = sums[2];
                    sums[0] = sums[1];
                    neighbors = 0;
                    if (x > 0)
                        AccumulateArgb8888Neighbor(
                            sums,
                            reinterpret_cast<u8 *>(pixelCursor - 1),
                            &neighbors);
                    if (x < description.Width - 1)
                        AccumulateArgb8888Neighbor(
                            sums,
                            reinterpret_cast<u8 *>(pixelCursor + 1),
                            &neighbors);
                    if (y > 0)
                        AccumulateArgb8888Neighbor(
                            sums,
                            reinterpret_cast<u8 *>(
                                pixelCursor +
                                (-locked.Pitch / 4)),
                            &neighbors);
                    if (y < description.Height - 1)
                        AccumulateArgb8888Neighbor(
                            sums,
                            reinterpret_cast<u8 *>(
                                pixelCursor +
                                locked.Pitch / 4),
                            &neighbors);
                    if (neighbors > 1)
                    {
                        sums[0] /= neighbors;
                        sums[1] /= neighbors;
                        sums[2] /= neighbors;
                    }
                    reinterpret_cast<u8 *>(pixelCursor)[2] =
                        (u8)sums[0];
                    reinterpret_cast<u8 *>(pixelCursor)[1] =
                        (u8)sums[1];
                    reinterpret_cast<u8 *>(pixelCursor)[0] =
                        (u8)sums[2];
                }
                pixelCursor++;
            }
        }
        break;
    }

    case D3DFMT_A1R5G5B5:
    {
        u32 sums[3];
        PixelArgb1555 *pixelCursor;
        u32 neighbors;
        u32 x;
        u32 y;

        for (y = 0;
             y < description.Height;
             y++)
        {
            pixelCursor = reinterpret_cast<PixelArgb1555 *>(
                reinterpret_cast<u8 *>(locked.pBits) +
                locked.Pitch * y);
            for (x = 0;
                 x < description.Width;
                 x++)
            {
                if (pixelCursor->alpha == 0)
                {
                    sums[2] = 0;
                    sums[1] = sums[2];
                    sums[0] = sums[1];
                    neighbors = 0;
                    if (x > 0)
                        AccumulateArgb1555Neighbor(
                            sums, pixelCursor - 1,
                            &neighbors);
                    if (x < description.Width - 1)
                        AccumulateArgb1555Neighbor(
                            sums, pixelCursor + 1,
                            &neighbors);
                    if (y > 0)
                        AccumulateArgb1555Neighbor(
                            sums,
                            pixelCursor +
                                (-locked.Pitch / 2),
                            &neighbors);
                    if (y < description.Height - 1)
                        AccumulateArgb1555Neighbor(
                            sums,
                            pixelCursor + locked.Pitch / 2,
                            &neighbors);
                    if (neighbors > 1)
                    {
                        sums[0] /= neighbors;
                        sums[1] /= neighbors;
                        sums[2] /= neighbors;
                    }
                    pixelCursor->red = (u8)sums[0];
                    pixelCursor->green = (u8)sums[1];
                    pixelCursor->blue = (u8)sums[2];
                }
                pixelCursor++;
            }
        }
        break;
    }

    case D3DFMT_A4R4G4B4:
    {
        u32 sums[3];
        PixelArgb4444 *pixelCursor;
        u32 neighbors;
        u32 x;
        u32 y;

        for (y = 0;
             y < description.Height;
             y++)
        {
            pixelCursor = reinterpret_cast<PixelArgb4444 *>(
                reinterpret_cast<u8 *>(locked.pBits) +
                locked.Pitch * y);
            for (x = 0;
                 x < description.Width;
                 x++)
            {
                if (pixelCursor->alpha == 0)
                {
                    sums[2] = 0;
                    sums[1] = sums[2];
                    sums[0] = sums[1];
                    neighbors = 0;
                    if (x > 0)
                        AccumulateArgb4444Neighbor(
                            sums, pixelCursor - 1,
                            &neighbors);
                    if (x < description.Width - 1)
                        AccumulateArgb4444Neighbor(
                            sums, pixelCursor + 1,
                            &neighbors);
                    if (y > 0)
                        AccumulateArgb4444Neighbor(
                            sums,
                            pixelCursor +
                                (-locked.Pitch / 2),
                            &neighbors);
                    if (y < description.Height - 1)
                        AccumulateArgb4444Neighbor(
                            sums,
                            pixelCursor + locked.Pitch / 2,
                            &neighbors);
                    if (neighbors > 1)
                    {
                        sums[0] /= neighbors;
                        sums[1] /= neighbors;
                        sums[2] /= neighbors;
                    }
                    pixelCursor->red = (u8)sums[0];
                    pixelCursor->green = (u8)sums[1];
                    pixelCursor->blue = (u8)sums[2];
                }
                pixelCursor++;
            }
        }
        break;
    }
    }

    surface->UnlockRect();
    surface->Release();
}

i32 AnmManager::LoadTexture(AnmTextureEntry *entry, u8 *data,
                            i32 size, i32 format, i32, i32 hasData)
{
    AnmFileEntryV4 *fileEntry;
    AnmTextureHeader *textureHeader;
    RECT rect;
    IDirect3DSurface8 *level;

    format = GetAnmFormat(format);
    entry->sourceByteCount = size;

    level = NULL;
    entry->texture->GetSurfaceLevel(0, &level);
    if (hasData == ANM_TEXTURE_UPLOAD_IMAGE_FILE)
    {
        D3DXLoadSurfaceFromFileInMemory(level, NULL, NULL, data,
                                        size, NULL, D3DX_FILTER_NONE, 0, NULL);
    }
    else
    {
        fileEntry = reinterpret_cast<AnmFileEntryV4 *>(data);
        textureHeader = reinterpret_cast<AnmTextureHeader *>(
            reinterpret_cast<u8 *>(fileEntry) +
            fileEntry->textureOffset);
        rect.left = 0;
        rect.top = 0;
        rect.right = textureHeader->width;
        rect.bottom = textureHeader->height;
        D3DXLoadSurfaceFromMemory(
            level, NULL, NULL,
            reinterpret_cast<u8 *>(fileEntry) +
                fileEntry->textureOffset + sizeof(AnmTextureHeader),
            g_TextureFormatD3D8Mapping[textureHeader->format],
            g_TextureFormatBytesPerPixel[textureHeader->format] *
                textureHeader->width,
            NULL, &rect, D3DX_FILTER_NONE, 0);
    }
    level->Release();
    this->ApplyTextureAlphaBleed(entry);
    entry->bytesPerPixel = g_TextureFormatBytesPerPixel[format];
    return 0;
}

#pragma var_order(textureSurface, imageRect, desc, \
                  bitmapRect, dataRect, regionHeader, \
                  regionRawEntry, this)
i32 AnmManager::LoadTextureRegion(AnmTextureEntry *entry,
                                  u8 *data, i32 size, i32 format,
                                  i32, i32 hasData, i32 top)
{
    RECT imageRect;
    IDirect3DSurface8 *textureSurface;
    D3DSURFACE_DESC desc;
    RECT dataRect;
    RECT bitmapRect;
    AnmTextureHeader *regionHeader;
    AnmFileEntryV4 *regionRawEntry;

    format = GetAnmFormat(format);
    entry->sourceByteCount = size;

    textureSurface = NULL;
    entry->texture->GetSurfaceLevel(0, &textureSurface);
    if (hasData == ANM_TEXTURE_UPLOAD_IMAGE_FILE)
    {
        textureSurface->GetDesc(&desc);
        imageRect.left = 0;
        imageRect.top = top;
        imageRect.right = desc.Width;
        imageRect.bottom = desc.Height;
        D3DXLoadSurfaceFromFileInMemory(
            textureSurface, NULL, &imageRect, data, size, NULL,
            D3DX_FILTER_NONE, 0, NULL);
    }
    else
    {
        regionRawEntry = reinterpret_cast<AnmFileEntryV4 *>(data);
        regionHeader = reinterpret_cast<AnmTextureHeader *>(
            reinterpret_cast<u8 *>(regionRawEntry) +
            regionRawEntry->textureOffset);
        bitmapRect.left = 0;
        bitmapRect.top = 0;
        bitmapRect.right = regionHeader->width;
        bitmapRect.bottom = regionHeader->height;
        dataRect.left = 0;
        dataRect.top = top;
        dataRect.right = regionHeader->width;
        dataRect.bottom = regionHeader->height + top;
        D3DXLoadSurfaceFromMemory(
            textureSurface, NULL, &dataRect,
            reinterpret_cast<u8 *>(regionRawEntry) +
                regionRawEntry->textureOffset + sizeof(AnmTextureHeader),
            g_TextureFormatD3D8Mapping[regionHeader->format],
            g_TextureFormatBytesPerPixel[regionHeader->format] *
                regionHeader->width,
            NULL, &bitmapRect, D3DX_FILTER_NONE, 0);
    }
    textureSurface->Release();
    this->ApplyTextureAlphaBleed(entry);
    entry->bytesPerPixel = g_TextureFormatBytesPerPixel[format];
    return 0;
}





void AnmTextureEntry::Clear()
{
    D3DSURFACE_DESC description;
    D3DLOCKED_RECT locked;
    IDirect3DSurface8 *surface;

    this->texture->GetSurfaceLevel(0, &surface);
    surface->GetDesc(&description);
    surface->LockRect(&locked, NULL, 0);
    memset(locked.pBits, 0,
           locked.Pitch * description.Height);
    surface->UnlockRect();
    if (surface != NULL)
    {
        surface->Release();
        surface = NULL;
    }
}

} // namespace th095
