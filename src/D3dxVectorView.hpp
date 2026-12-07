#pragma once

// Borrow the XYZ prefix of a Float3 or a vertex for a D3DX call. Keep the
// original cast expression: /Ob0 must not introduce an accessor call.
#define D3DXVECTOR3_PTR(pointer) reinterpret_cast<D3DXVECTOR3 *>(pointer)
#define D3DXVECTOR3_CONST_PTR(pointer) reinterpret_cast<const D3DXVECTOR3 *>(pointer)

// DrawMode7 consumes a quad's XYZ and texture U as the four-vector. The
// AnmQuadVertex layout fixes U at +0x0C; W is not synthesized as 1.
#define D3DX_XYZU_PTR(pointer) reinterpret_cast<D3DXVECTOR4 *>(pointer)
