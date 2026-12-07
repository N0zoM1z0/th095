// Fixed-format D3DX operations used by the TH095 Linux preview.
#include "th095-apis.hpp"
#include <limits.h>
#include <string.h>

namespace {
struct Format
{
    UINT bytes;
    UINT shift[4], bits[4]; // B, G, R, A
};
static const Format bgra={4,{0,8,16,24},{8,8,8,8}};
static const Format bgrx={4,{0,8,16,24},{8,8,8,0}};
static const Format bgr={3,{0,8,16,0},{8,8,8,0}};
static const Format a4444={2,{0,4,8,12},{4,4,4,4}};
static const Format a1555={2,{0,5,10,15},{5,5,5,1}};
static const Format x1555={2,{0,5,10,15},{5,5,5,0}};
static const Format b565={2,{0,5,11,0},{5,6,5,0}};

static const Format *PixelFormat(D3DFORMAT value)
{
    switch (value)
    {
    case D3DFMT_A8R8G8B8: return &bgra;
    case D3DFMT_X8R8G8B8: return &bgrx;
    case D3DFMT_R8G8B8: return &bgr;
    case D3DFMT_A4R4G4B4: return &a4444;
    case D3DFMT_A1R5G5B5: return &a1555;
    case D3DFMT_X1R5G5B5: return &x1555;
    case D3DFMT_R5G6B5: return &b565;
    default: return NULL;
    }
}

typedef unsigned long long Wide;
static UINT ChannelMax(UINT bits) { return (1U << bits)-1U; }
static UINT DecodeMax(UINT bits) { return bits ? ChannelMax(bits) : 1; }
static void Decode(const BYTE *bytes, const Format &format, D3DCOLOR key, UINT *components)
{
    DWORD word=0;
    memcpy(&word,bytes,format.bytes);
    DWORD keyFormat=0;
    for (UINT c=0;c<4;++c)
    {
        UINT mask=ChannelMax(format.bits[c]);
        components[c]=mask ? (UINT)((word>>format.shift[c])&mask) : 1;
        if (key) keyFormat |= (DWORD)((components[c]*255+DecodeMax(format.bits[c])/2)/DecodeMax(format.bits[c]))<<(8*c);
    }
    if (key && key==keyFormat)
        for (UINT c=0;c<4;++c) components[c]=0;
}

// Scale a rational channel, rounding ties up. The bitwise division avoids
// multiplying two large integers merely to quantize to at most eight bits.
static UINT Scale(Wide numerator, Wide denominator, UINT max)
{
    if (!max) return 0;
    if (numerator>=denominator) return max;
    if (numerator <= (ULLONG_MAX-denominator/2)/max)
        return (UINT)((numerator*max+denominator/2)/denominator);
    Wide rest=0;
    UINT result=0;
    for (UINT bit=128;bit;bit>>=1)
    {
        rest*=2;
        result*=2;
        if (rest>=denominator) { rest-=denominator; ++result; }
        if (max&bit)
        {
            rest+=numerator;
            if (rest>=denominator) { rest-=denominator; ++result; }
        }
    }
    return result+(rest>=denominator/2+denominator%2 ? 1 : 0);
}

static void Encode(BYTE *bytes, const Format &dest, const Format &source,
                   const Wide *components, Wide totalWeight)
{
    DWORD word=0;
    for (UINT c=0;c<4;++c)
        word |= (DWORD)Scale(components[c],totalWeight*DecodeMax(source.bits[c]),
                            ChannelMax(dest.bits[c]))<<dest.shift[c];
    memcpy(bytes,&word,dest.bytes);
}

static bool ValidRect(const RECT &r) { return r.left>=0 && r.top>=0 && r.left<r.right && r.top<r.bottom; }
static Wide Square(LONG v) { return (Wide)v*v; }
static Wide TriIntegral(LONG x,LONG unit)
{
    // The result is in units of 1 / (2 * unit * unit).
    if (x<=-unit) return 0;
    if (x<0) return Square(unit+x);
    if (x<unit) return 2*Square(unit)-Square(unit-x);
    return 2*Square(unit);
}

// The SDK triangle averages the linearly reconstructed source over the
// destination footprint. Near an edge its boundary taps wrap in the source rect.
struct TriangleFootprint
{
    LONG left,right,unit;
    LONG first,last;
    TriangleFootprint(LONG pixel,LONG sourceSize,LONG destSize)
      : left(2*pixel*sourceSize),right(2*(pixel+1)*sourceSize),unit(2*destSize)
    {
        first=left<destSize ? -1 : (left-destSize)/unit;
        last=(right+destSize-1)/unit;
    }
    Wide Weight(LONG sample) const
    {
        LONG center=sample*unit+unit/2;
        return TriIntegral(right-center,unit)-TriIntegral(left-center,unit);
    }
    Wide TotalWeight() const { return (Wide)2*unit*(right-left); }
};
static LONG Wrap(LONG n,LONG size) { return (n%size+size)%size; }
}

HRESULT D3DXLoadSurfaceFromMemory(IDirect3DSurface8 *surface, const PALETTEENTRY *destPalette,
    const RECT *destRect, const void *memory, D3DFORMAT sourceFormat, UINT pitch,
    const PALETTEENTRY *sourcePalette, const RECT *sourceRect, DWORD filter, D3DCOLOR key)
{
    const HRESULT invalid=(HRESULT)0x8876086cL; // D3DERR_INVALIDCALL
    D3DSURFACE_DESC desc;
    if (!surface || !memory || !sourceRect || destPalette || sourcePalette ||
        (filter!=D3DX_FILTER_NONE && filter!=D3DX_FILTER_POINT && filter!=D3DX_FILTER_TRIANGLE))
        return invalid;
    const Format *source=PixelFormat(sourceFormat);
    if (!source || FAILED(surface->GetDesc(&desc))) return invalid;
    const Format *dest=PixelFormat(desc.Format);
    RECT full={0,0,(LONG)desc.Width,(LONG)desc.Height};
    const RECT &dst=destRect ? *destRect : full;
    const RECT &src=*sourceRect;
    if (!dest || !ValidRect(src) || !ValidRect(dst) || dst.right>full.right || dst.bottom>full.bottom ||
        (UINT)src.right>pitch/source->bytes || (size_t)src.bottom>size_t(-1)/pitch)
        return invalid;
    LONG sw=src.right-src.left, sh=src.bottom-src.top;
    LONG dw=dst.right-dst.left, dh=dst.bottom-dst.top;
    // The triangle accumulators are sized for the TH095 i386 surface dimensions.
    if (filter==D3DX_FILTER_TRIANGLE && (sw>4096 || sh>4096 || dw>4096 || dh>4096)) return invalid;
    D3DLOCKED_RECT lock;
    HRESULT hr=surface->LockRect(&lock,NULL,0);
    if (FAILED(hr)) return hr;
    if (!lock.pBits || lock.Pitch<=0 || (UINT)dst.right>(UINT)lock.Pitch/dest->bytes)
    { surface->UnlockRect(); return invalid; }
    const BYTE *pixels=static_cast<const BYTE *>(memory);
    for (LONG y=0;y<dh;++y)
    {
        BYTE *row=static_cast<BYTE *>(lock.pBits)+(size_t)(dst.top+y)*lock.Pitch+(size_t)dst.left*dest->bytes;
        for (LONG x=0;x<dw;++x)
        {
            BYTE *out=row+(size_t)x*dest->bytes;
            if (filter==D3DX_FILTER_NONE && (x>=sw || y>=sh))
            { memset(out,0,dest->bytes); continue; }
            Wide channels[4]={0,0,0,0}, totalWeight=1;
            if (filter==D3DX_FILTER_TRIANGLE)
            {
                TriangleFootprint fx(x,sw,dw), fy(y,sh,dh);
                totalWeight=fx.TotalWeight()*fy.TotalWeight();
                for (LONG sy=fy.first;sy<=fy.last;++sy)
                    for (LONG sx=fx.first;sx<=fx.last;++sx)
                    {
                        UINT sample[4];
                        Decode(pixels+(size_t)(src.top+Wrap(sy,sh))*pitch+(size_t)(src.left+Wrap(sx,sw))*source->bytes,
                               *source,key,sample);
                        Wide w=fx.Weight(sx)*fy.Weight(sy);
                        for (UINT c=0;c<4;++c) channels[c]+=sample[c]*w;
                    }
            }
            else
            {
                LONG sx=filter==D3DX_FILTER_POINT ? (LONG)((long long)x*sw/dw) : x;
                LONG sy=filter==D3DX_FILTER_POINT ? (LONG)((long long)y*sh/dh) : y;
                const BYTE *in=pixels+(size_t)(src.top+sy)*pitch+(size_t)(src.left+sx)*source->bytes;
                if (filter==D3DX_FILTER_NONE && source==dest && !key)
                { memcpy(out,in,source->bytes); continue; }
                UINT sample[4];
                Decode(in,*source,key,sample);
                for (UINT c=0;c<4;++c) channels[c]=sample[c];
            }
            Encode(out,*dest,*source,channels,totalWeight);
        }
    }
    return surface->UnlockRect();
}

D3DXVECTOR4 *D3DXVec4Transform(D3DXVECTOR4 *out,const D3DXVECTOR4 *value,const D3DXMATRIX *m)
{
    const D3DXVECTOR4 v=*value;
    out->x=v.x*m->_11+v.y*m->_21+v.z*m->_31+v.w*m->_41;
    out->y=v.x*m->_12+v.y*m->_22+v.z*m->_32+v.w*m->_42;
    out->z=v.x*m->_13+v.y*m->_23+v.z*m->_33+v.w*m->_43;
    out->w=v.x*m->_14+v.y*m->_24+v.z*m->_34+v.w*m->_44;
    return out;
}
