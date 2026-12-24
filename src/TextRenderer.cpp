#include "ZunColor.hpp"
#include "TextRenderer.hpp"

#include "Global.hpp"

#include <string.h>

namespace th095
{

// Marks an empty buffer and ends the format table.
#define TEXT_FORMAT_NONE ((D3DFORMAT)-1)

DIFFABLE_STATIC(HFONT, g_TextFontWidth19);
DIFFABLE_STATIC(HFONT, g_TextFontWidth20OrMore);
DIFFABLE_STATIC(HFONT, g_TextFontWidth17OrLess);
DIFFABLE_STATIC(HFONT, g_TextFontWidth18);
DIFFABLE_STATIC(TextRenderBuffer, g_TextRenderBuffer);

DIFFABLE_STATIC_ARRAY_ASSIGN(TextRenderFormatInfo, 7,
                             g_TextRenderFormatInfoArray) = {
    {D3DFMT_X8R8G8B8, 32, 0x00000000, 0x00ff0000, 0x0000ff00,
     0x000000ff},
    {D3DFMT_A8R8G8B8, 32, 0xff000000, 0x00ff0000, 0x0000ff00,
     0x000000ff},
    {D3DFMT_X1R5G5B5, 16, 0x00000000, 0x00007c00, 0x000003e0,
     0x0000001f},
    {D3DFMT_R5G6B5, 16, 0x00000000, 0x0000f800, 0x000007e0,
     0x0000001f},
    {D3DFMT_A1R5G5B5, 16, 0x00008000, 0x00007c00, 0x000003e0,
     0x0000001f},
    {D3DFMT_A4R4G4B4, 16, 0x0000f000, 0x00000f00, 0x000000f0,
     0x0000000f},
    {TEXT_FORMAT_NONE, 0, 0, 0, 0, 0},
};

TextRenderBuffer::TextRenderBuffer()
{
    this->format = TEXT_FORMAT_NONE;
    this->width = 0;
    this->height = 0;
    this->hdc = 0;
    this->ownedBitmap = 0;
    this->previousSelectedBitmap = 0;
    this->bitmapBits = NULL;
}

TextRenderBuffer::~TextRenderBuffer()
{
    this->ReleaseBuffer();
}

bool TextRenderBuffer::ReleaseBuffer()
{
    if (this->hdc)
    {
        SelectObject(this->hdc, this->previousSelectedBitmap);
        DeleteDC(this->hdc);
        DeleteObject(this->ownedBitmap);
        this->format = TEXT_FORMAT_NONE;
        this->width = 0;
        this->height = 0;
        this->hdc = 0;
        this->ownedBitmap = 0;
        this->previousSelectedBitmap = 0;
        this->bitmapBits = NULL;
        return true;
    }
    else
    {
        return false;
    }
}

bool TextRenderBuffer::AllocateBufferWithFallback(
    i32 width, i32 height, D3DFORMAT format)
{
    if (this->TryAllocateBuffer(width, height, format))
    {
        return true;
    }

    if (format == D3DFMT_A1R5G5B5 || format == D3DFMT_A4R4G4B4)
    {
        return this->TryAllocateBuffer(width, height, D3DFMT_A8R8G8B8);
    }
    if (format == D3DFMT_R5G6B5)
    {
        return this->TryAllocateBuffer(width, height, D3DFMT_X8R8G8B8);
    }
    return false;
}

typedef char TextBitmapInfoSizeIs6C[
    (sizeof(BITMAPV4HEADER) == 0x6c) ? 1 : -1];

bool TextRenderBuffer::TryAllocateBuffer(i32 width, i32 height,
                                         D3DFORMAT format)
{
    // The names and declaration order fix the VC7.1 stack layout.
    u8 *imageData;
    HBITMAP bitmapObj;
    TextRenderFormatInfo *formatInfo;
    BITMAPV4HEADER bitmapInfo;
    HGDIOBJ previousObject;
    HDC compatibleDc;
    i32 pitch;

    this->ReleaseBuffer();
    memset(&bitmapInfo, 0, sizeof(bitmapInfo));
    formatInfo = this->GetFormatInfo(format);
    if (formatInfo == NULL)
    {
        return false;
    }
    pitch =
        ((((width * formatInfo->bitCount) / 8) + 3) / 4) * 4;
    bitmapInfo.bV4Size = sizeof(bitmapInfo);
    bitmapInfo.bV4Width = width;
    bitmapInfo.bV4Height = -(height + 1);
    bitmapInfo.bV4Planes = 1;
    bitmapInfo.bV4BitCount = formatInfo->bitCount;
    bitmapInfo.bV4SizeImage = height * pitch;
    if (format != D3DFMT_X1R5G5B5 && format != D3DFMT_X8R8G8B8)
    {
        bitmapInfo.bV4V4Compression = BI_BITFIELDS;
        bitmapInfo.bV4RedMask = formatInfo->redMask;
        bitmapInfo.bV4GreenMask = formatInfo->greenMask;
        bitmapInfo.bV4BlueMask = formatInfo->blueMask;
        bitmapInfo.bV4AlphaMask = formatInfo->alphaMask;
    }
    bitmapObj = CreateDIBSection(
        NULL, reinterpret_cast<BITMAPINFO *>(&bitmapInfo), DIB_RGB_COLORS,
        reinterpret_cast<void **>(&imageData), NULL, 0);
    if (bitmapObj == NULL)
    {
        return false;
    }
    memset(imageData, 0, bitmapInfo.bV4SizeImage);
    compatibleDc = CreateCompatibleDC(NULL);
    previousObject =
        SelectObject(compatibleDc, bitmapObj);
    this->hdc = compatibleDc;
    this->ownedBitmap = bitmapObj;
    this->bitmapBits = imageData;
    this->imageSizeInBytes = bitmapInfo.bV4SizeImage;
    this->previousSelectedBitmap = previousObject;
    this->width = width;
    this->height = height;
    this->format = format;
    this->imageWidthInBytes = pitch;
    return true;
}

TextRenderFormatInfo *TextRenderBuffer::GetFormatInfo(D3DFORMAT format)
{
    i32 formatIndex;

    for (formatIndex = 0;
         g_TextRenderFormatInfoArray[formatIndex].format != TEXT_FORMAT_NONE &&
         g_TextRenderFormatInfoArray[formatIndex].format != format;
         formatIndex++)
    {
    }
    if (format == TEXT_FORMAT_NONE)
    {
        return NULL;
    }
    return &g_TextRenderFormatInfoArray[formatIndex];
}

// Text is drawn at twice the sprite size into one shared buffer, with a black
// shadow offset behind the glyphs.
enum
{
    TEXT_BUFFER_WIDTH = 1024,
    TEXT_BUFFER_HEIGHT = 64,
    TEXT_SUPERSAMPLING = 2,
    TEXT_SHADOW_OFFSET = 3,
    // Rows touched by a line: the shadow extends it on both sides.
    TEXT_SHADOW_ROWS = TEXT_SHADOW_OFFSET * 2,
    // Font heights chosen by glyph width.
    TEXT_FONT_HEIGHT_WIDTH_17_OR_LESS = 30,
    TEXT_FONT_HEIGHT_WIDTH_18 = 34,
    TEXT_FONT_HEIGHT_WIDTH_19 = 36,
    TEXT_FONT_HEIGHT_WIDTH_20_OR_MORE = 38,
};

void __fastcall TextRenderer::CreateTextBuffer()
{
    u32 index;

    g_TextRenderBuffer.AllocateBufferWithFallback(TEXT_BUFFER_WIDTH, TEXT_BUFFER_HEIGHT,
                                                   D3DFMT_A4R4G4B4);
    for (index = 0; index < sizeof(g_TextRenderBuffer.startupRandomSamples); index++)
    {
        g_TextRenderBuffer.startupRandomSamples[index] =
            static_cast<u8>((g_Rng.GetRandomU16() >> 8) / 2);
    }
    g_TextFontWidth17OrLess = CreateFontA(
        TEXT_FONT_HEIGHT_WIDTH_17_OR_LESS, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, SHIFTJIS_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        FIXED_PITCH | FF_ROMAN,
        "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e");
    g_TextFontWidth18 = CreateFontA(
        TEXT_FONT_HEIGHT_WIDTH_18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, SHIFTJIS_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        FIXED_PITCH | FF_ROMAN,
        "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e");
    g_TextFontWidth19 = CreateFontA(
        TEXT_FONT_HEIGHT_WIDTH_19, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, SHIFTJIS_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        FIXED_PITCH | FF_ROMAN,
        "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e");
    g_TextFontWidth20OrMore = CreateFontA(
        TEXT_FONT_HEIGHT_WIDTH_20_OR_MORE, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, SHIFTJIS_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        FIXED_PITCH | FF_ROMAN,
        "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e");
}

void __fastcall TextRenderer::ReleaseTextBuffer()
{
    g_TextRenderBuffer.ReleaseBuffer();
    DeleteObject(g_TextFontWidth17OrLess);
    DeleteObject(g_TextFontWidth18);
    DeleteObject(g_TextFontWidth19);
    DeleteObject(g_TextFontWidth20OrMore);
}

bool TextRenderBuffer::InvertAlpha(i32 rowCount, BOOL unused)
{
    i32 rowBytes;
    PixelArgb1555 *bufferCursor;
    i32 regionByteCount;
    i32 byteOffset;
    u8 *bufferRegion;

    (void)unused;
    rowBytes = this->imageWidthInBytes;
    regionByteCount = rowBytes * rowCount;
    bufferRegion = this->bitmapBits;

    switch (this->format)
    {
    case D3DFMT_A8R8G8B8:
        for (byteOffset = 3;
             byteOffset < regionByteCount;
             byteOffset += 4)
        {
            bufferRegion[byteOffset] ^= 0xff;
        }
        break;

    case D3DFMT_A1R5G5B5:
    {
        bufferCursor =
            reinterpret_cast<PixelArgb1555 *>(bufferRegion);
        for (byteOffset = 0;
             byteOffset < regionByteCount;
             byteOffset += 2, bufferCursor++)
        {
            bufferCursor->alpha ^= 1;
            if (bufferCursor->alpha != 0)
            {
            }
            else
            {
                bufferCursor->red = 0;
                bufferCursor->green = 0;
                bufferCursor->blue = 0;
            }
        }
        break;
    }

    case D3DFMT_A4R4G4B4:
        for (byteOffset = 1;
             byteOffset < regionByteCount;
             byteOffset += 2)
        {
            bufferRegion[byteOffset] ^= 0xf0;
        }
        break;

    default:
        return false;
    }
    return true;
}


// Each pixel format has its own locals; the names give VC7.1 their retail order
// around the scalar locals.
bool TextRenderBuffer::ApplyAlphaBleed(i32 rowCount)
{
    i32 argb4444LowerPitch;
    i32 argb4444UpperPitch;
    i32 lowerPitch;
    i32 argb8888PitchAbove;
    i32 textWidth;
    u32 totals16[3];
    PixelArgb4444 *pixel16;
    u32 sampleCount16;
    u32 column16;
    u32 texelY16;
    u32 colorTotals32[3];
    u32 *output32;
    u32 neighborCount32;
    u32 destX32;
    u32 pixelY32;
    TextRenderBuffer *renderTarget;
    i32 bufferBytes;
    bool bleedUnusedFlag;
    u8 *regionCopy;

    textWidth = this->imageWidthInBytes;
    bufferBytes = textWidth * rowCount;
    regionCopy = this->bitmapBits;
    renderTarget = this;
    bleedUnusedFlag = false;
    (void)bufferBytes;
    (void)regionCopy;
    (void)renderTarget;
    (void)bleedUnusedFlag;

    switch (this->format)
    {
    case D3DFMT_A8R8G8B8:
        output32 = reinterpret_cast<u32 *>(this->bitmapBits);
        for (pixelY32 = 0;
             pixelY32 < static_cast<u32>(rowCount);
             pixelY32++)
        {
            for (destX32 = 0;
                 destX32 < static_cast<u32>(this->width);
                 destX32++)
            {
                if (reinterpret_cast<u8 *>(output32)[3] == 0)
                {
                    colorTotals32[2] = 0;
                    colorTotals32[1] = colorTotals32[2];
                    colorTotals32[0] = colorTotals32[1];
                    neighborCount32 = 0;
                    if (destX32 > 0)
                    {
                        AccumulateArgb8888Neighbor(
                            colorTotals32,
                            reinterpret_cast<u8 *>(output32 - 1),
                            &neighborCount32);
                    }
                    if (destX32 <
                        static_cast<u32>(this->width - 1))
                    {
                        AccumulateArgb8888Neighbor(
                            colorTotals32,
                            reinterpret_cast<u8 *>(output32 + 1),
                            &neighborCount32);
                    }
                    if (pixelY32 > 0)
                    {
                        argb8888PitchAbove = this->imageWidthInBytes;
                        AccumulateArgb8888Neighbor(
                            colorTotals32,
                            reinterpret_cast<u8 *>(
                                output32 +
                                (-argb8888PitchAbove) / 4),
                            &neighborCount32);
                    }
                    if (pixelY32 <
                        static_cast<u32>(this->height - 1))
                    {
                        lowerPitch = this->imageWidthInBytes;
                        AccumulateArgb8888Neighbor(
                            colorTotals32,
                            reinterpret_cast<u8 *>(
                                output32 +
                                lowerPitch / 4),
                            &neighborCount32);
                    }
                    if (neighborCount32 > 1)
                    {
                        colorTotals32[0] /=
                            neighborCount32;
                        colorTotals32[1] /=
                            neighborCount32;
                        colorTotals32[2] /=
                            neighborCount32;
                    }
                    reinterpret_cast<u8 *>(output32)[2] =
                        static_cast<u8>(colorTotals32[0]);
                    reinterpret_cast<u8 *>(output32)[1] =
                        static_cast<u8>(colorTotals32[1]);
                    reinterpret_cast<u8 *>(output32)[0] =
                        static_cast<u8>(colorTotals32[2]);
                }
                output32++;
            }
        }
        break;

    case D3DFMT_A4R4G4B4:
        pixel16 =
            reinterpret_cast<PixelArgb4444 *>(this->bitmapBits);
        for (texelY16 = 0;
             texelY16 < static_cast<u32>(rowCount);
             texelY16++)
        {
            for (column16 = 0;
                 column16 < static_cast<u32>(this->width);
                 column16++)
            {
                if (pixel16->alpha == 0)
                {
                    totals16[2] = 0;
                    totals16[1] = totals16[2];
                    totals16[0] = totals16[1];
                    sampleCount16 = 0;
                    if (column16 > 0)
                    {
                        AccumulateArgb4444Neighbor(
                            totals16, pixel16 - 1,
                            &sampleCount16);
                    }
                    if (column16 <
                        static_cast<u32>(this->width - 1))
                    {
                        AccumulateArgb4444Neighbor(
                            totals16, pixel16 + 1,
                            &sampleCount16);
                    }
                    if (texelY16 > 0)
                    {
                        argb4444UpperPitch = this->imageWidthInBytes;
                        AccumulateArgb4444Neighbor(
                            totals16,
                            pixel16 +
                                (-argb4444UpperPitch) / 2,
                            &sampleCount16);
                    }
                    if (texelY16 <
                        static_cast<u32>(this->height - 1))
                    {
                        argb4444LowerPitch = this->imageWidthInBytes;
                        AccumulateArgb4444Neighbor(
                            totals16,
                            pixel16 +
                                argb4444LowerPitch / 2,
                            &sampleCount16);
                    }
                    if (sampleCount16 > 1)
                    {
                        totals16[0] /=
                            sampleCount16;
                        totals16[1] /=
                            sampleCount16;
                        totals16[2] /=
                            sampleCount16;
                    }
                    pixel16->red =
                        static_cast<u8>(totals16[0]);
                    pixel16->green =
                        static_cast<u8>(totals16[1]);
                    pixel16->blue =
                        static_cast<u8>(totals16[2]);
                }
                pixel16++;
            }
        }
        break;
    }
    return true;
}


void __fastcall TextRenderer::RenderTextToTextureBold(
    i32 x, i32 y, i32 width, i32 height, i32 glyphWidth,
    i32 glyphHeight, COLORREF textColor, COLORREF shadowColor,
    const char *text, IDirect3DTexture8 *texture)
{
    HGDIOBJ oldFont;
    HFONT font;
    HDC dc;
    i32 length;

    font = glyphWidth <= 17 ? g_TextFontWidth17OrLess
                     : glyphWidth <= 18 ? g_TextFontWidth18
                     : glyphWidth <= 19 ? g_TextFontWidth19
                                        : g_TextFontWidth20OrMore;

    memset(g_TextRenderBuffer.bitmapBits, 0,
           g_TextRenderBuffer.imageSizeInBytes);
    dc = g_TextRenderBuffer.hdc;
    oldFont = SelectObject(dc, font);
    g_TextRenderBuffer.InvertAlpha(glyphWidth * TEXT_SUPERSAMPLING + TEXT_SHADOW_ROWS, FALSE);
    SetBkMode(dc, TRANSPARENT);

    length = strlen(text);
    SetTextColor(dc, 0);
    TextOutA(dc, x * TEXT_SUPERSAMPLING + TEXT_SHADOW_OFFSET,
             TEXT_SHADOW_OFFSET, text, length);
    SetTextColor(dc, textColor);
    TextOutA(dc, x * TEXT_SUPERSAMPLING, 0, text, length);

    SelectObject(dc, oldFont);
    g_TextRenderBuffer.InvertAlpha(
        glyphWidth * TEXT_SUPERSAMPLING + TEXT_SHADOW_ROWS, shadowColor == COLOR_WHITE);
    g_TextRenderBuffer.ApplyAlphaBleed(glyphWidth * TEXT_SUPERSAMPLING + TEXT_SHADOW_ROWS);
    SelectObject(dc, oldFont);

    {
        u8 *sourceBits;
        D3DFORMAT format;
        i32 sourcePitch;
        IDirect3DSurface8 *surface;
        RECT destRect;
        RECT textArea;

        destRect.left = 0;
        destRect.top = y;
        destRect.right = width;
        destRect.bottom = y + glyphHeight;
        textArea.left = 0;
        textArea.top = 0;
        textArea.right = width * TEXT_SUPERSAMPLING;
        textArea.bottom = glyphWidth * TEXT_SUPERSAMPLING;
        if (textArea.right > TEXT_BUFFER_WIDTH)
        {
            textArea.right = TEXT_BUFFER_WIDTH;
        }

        texture->GetSurfaceLevel(0, &surface);
        sourcePitch = g_TextRenderBuffer.imageWidthInBytes;
        format = g_TextRenderBuffer.format;
        sourceBits = g_TextRenderBuffer.bitmapBits;
        D3DXLoadSurfaceFromMemory(
            surface, NULL, &destRect,
            sourceBits, format,
            sourcePitch, NULL, &textArea,
            D3DX_FILTER_TRIANGLE, 0);
        if (surface != NULL)
        {
            surface->Release();
            surface = NULL;
        }
    }
}

} // namespace th095
