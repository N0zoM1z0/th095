#include "AnmManager.hpp"
#include "ScoreData.hpp"

#include <string.h>

namespace th095
{

enum
{
    SCENE_PREVIEW_ALPHA_OPAQUE = 0xff,
    SCENE_PREVIEW_ALPHA_HIGH_NIBBLE = 0xf0,
    SCENE_PREVIEW_WIDTH = 256,
    SCENE_PREVIEW_HEIGHT = 192,
};




ZunResult ResultSaveData::LoadScenePreviewTexture(
    AnmLoaded *anm, i32 textureIndex, i32 sceneIndex)
{
    u8 *row;
    i32 blankY;
    u8 *output;
    RECT region;
    i32 column;
    i32 line;
    D3DLOCKED_RECT lockRect;
    IDirect3DSurface8 *surface;

    surface = NULL;
    anm->textures[textureIndex].texture->GetSurfaceLevel(0,
                                                         &surface);
    if (this->bestShotRecords[sceneIndex].componentsLoaded != 0)
    {
        region.left = 0;
        region.top = 0;
        region.right =
            this->bestShotRecords[sceneIndex].width;
        region.bottom =
            this->bestShotRecords[sceneIndex].height;
        D3DXLoadSurfaceFromMemory(
            surface, NULL, &region,
            g_ResultSaveData->bestShotRecords[sceneIndex].pixelData,
            this->bestShotRecords[sceneIndex].bytesPerPixel ==
                    RESULT_BEST_SHOT_BGR24_BYTES
                ? D3DFMT_R8G8B8
                : D3DFMT_A4R4G4B4,
            this->bestShotRecords[sceneIndex].width *
                this->bestShotRecords[sceneIndex].bytesPerPixel,
            NULL, &region, D3DX_FILTER_POINT, 0);

        surface->LockRect(&lockRect, NULL, 0);
        for (line = 0; line < SCENE_PREVIEW_HEIGHT; line++)
        {
            output =
                reinterpret_cast<u8 *>(lockRect.pBits) +
                line * lockRect.Pitch;
            // The retail upload checks the D3D row pitch here. Both branches
            // walk four-byte pixels, including when the decoded source is 16-bit.
            if (lockRect.Pitch == 4)
            {
                for (column = 0; column < SCENE_PREVIEW_WIDTH; column++)
                {
                    output[3] = SCENE_PREVIEW_ALPHA_OPAQUE;
                    output += 4;
                }
            }
            else
            {
                for (column = 0; column < SCENE_PREVIEW_WIDTH; column++)
                {
                    output[3] |= SCENE_PREVIEW_ALPHA_HIGH_NIBBLE;
                    output += 4;
                }
            }
        }
        surface->UnlockRect();
    }
    else
    {
        surface->LockRect(&lockRect, NULL, 0);
        for (blankY = 0; blankY < SCENE_PREVIEW_HEIGHT; blankY++)
        {
            row =
                reinterpret_cast<u8 *>(lockRect.pBits) +
                blankY * lockRect.Pitch;
            memset(row, 0,
                   anm->textures[textureIndex].bytesPerPixel * SCENE_PREVIEW_WIDTH);
        }
        surface->UnlockRect();
    }
    surface->Release();
    return ZUN_SUCCESS;
}

} // namespace th095
