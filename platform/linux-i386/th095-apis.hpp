// TH095 additions to the pinned Linux compatibility headers.
#pragma once
#include <d3dx8.h>
#include <dinput.h>
#include <shobjidl.h>
#include <shlguid.h>

// The borrowed TH08 header erases this spelling; TH095's Win32-derived
// callbacks still need the actual i386 convention, just like WorkerCallback.
#undef __fastcall
#define __fastcall __attribute__((fastcall))

#define DIK_L 0x26
#define DIDFT_AXIS 3
#define DI8DEVCLASS_GAMECTRL 4
#define GWLP_HINSTANCE (-6)
#define GetWindowLongPtrA GetWindowLongA // SDK alias on i386.
extern const DIDATAFORMAT c_dfDIJoystick2;
typedef IShellLink IShellLinkA;
#define IID_IShellLinkA IID_IShellLink
#define D3DX_PI ((FLOAT)3.141592654f)
#define D3DX_FILTER_POINT 2
#define D3DX_FILTER_LINEAR 3
#define D3DX_FILTER_TRIANGLE 4

struct D3DXVECTOR4 { FLOAT x, y, z, w; };
struct PALETTEENTRY { BYTE peRed, peGreen, peBlue, peFlags; };
D3DXVECTOR4 *D3DXVec4Transform(D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXMATRIX *);
HRESULT D3DXLoadSurfaceFromMemory(IDirect3DSurface8 *, const PALETTEENTRY *, const RECT *,
    const void *, D3DFORMAT, UINT, const PALETTEENTRY *, const RECT *, DWORD, D3DCOLOR);

#ifndef LANG_NEUTRAL
#define LANG_NEUTRAL 0x00
#define SUBLANG_DEFAULT 0x01
#define MAKELANGID(primary, sublanguage) ((WORD)(((sublanguage) << 10) | (primary)))
#endif
#define BI_BITFIELDS 3
#pragma pack(push, 2)
struct BITMAPFILEHEADER
{
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1, bfReserved2;
    DWORD bfOffBits;
};
#pragma pack(pop)
struct CIEXYZ { LONG ciexyzX, ciexyzY, ciexyzZ; };
struct CIEXYZTRIPLE { CIEXYZ ciexyzRed, ciexyzGreen, ciexyzBlue; };
struct BITMAPV4HEADER
{
    DWORD bV4Size;
    LONG bV4Width, bV4Height;
    WORD bV4Planes, bV4BitCount;
    DWORD bV4V4Compression, bV4SizeImage;
    LONG bV4XPelsPerMeter, bV4YPelsPerMeter;
    DWORD bV4ClrUsed, bV4ClrImportant;
    DWORD bV4RedMask, bV4GreenMask, bV4BlueMask, bV4AlphaMask, bV4CSType;
    CIEXYZTRIPLE bV4Endpoints;
    DWORD bV4GammaRed, bV4GammaGreen, bV4GammaBlue;
};
