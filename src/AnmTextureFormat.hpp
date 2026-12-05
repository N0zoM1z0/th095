#ifndef TH095_ANM_TEXTURE_FORMAT_HPP
#define TH095_ANM_TEXTURE_FORMAT_HPP

#include "inttypes.hpp"
#include <d3d8.h>

namespace th095
{

// Render backend mapping for the six serialized ANM texture format IDs.
extern const D3DFORMAT g_TextureFormatD3D8Mapping[6];
extern const u32 g_TextureFormatBytesPerPixel[6];
i32 __fastcall GetAnmFormat(i32 format);

} // namespace th095

#endif
