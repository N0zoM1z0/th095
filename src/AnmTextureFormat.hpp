#ifndef TH095_ANM_TEXTURE_FORMAT_HPP
#define TH095_ANM_TEXTURE_FORMAT_HPP

#include "inttypes.hpp"
#include <d3d8.h>

namespace th095
{

// THTX format IDs index both tables; they are not D3DFORMAT values.
enum AnmTextureFormatId
{
    ANM_TEXTURE_FORMAT_UNSPECIFIED = 0,
    ANM_TEXTURE_FORMAT_A8R8G8B8 = 1,
    ANM_TEXTURE_FORMAT_A1R5G5B5 = 2,
    ANM_TEXTURE_FORMAT_R5G6B5 = 3,
    ANM_TEXTURE_FORMAT_R8G8B8 = 4,
    ANM_TEXTURE_FORMAT_A4R4G4B4 = 5,
};

enum { ANM_TEXTURE_FORMAT_COUNT = 6 };

// LoadTexture and LoadTextureRegion interpret zero as an image file in
// memory and any nonzero value as an ANM entry with embedded THTX pixels.
enum AnmTextureUploadSource
{
    ANM_TEXTURE_UPLOAD_IMAGE_FILE = 0,
    ANM_TEXTURE_UPLOAD_EMBEDDED = 1,
};

extern const D3DFORMAT g_TextureFormatD3D8Mapping[ANM_TEXTURE_FORMAT_COUNT];
extern const u32 g_TextureFormatBytesPerPixel[ANM_TEXTURE_FORMAT_COUNT];
i32 __fastcall GetAnmFormat(i32 format);

} // namespace th095

#endif
