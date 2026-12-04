#pragma once

#include "Global.hpp"
#include "FrontEndGlobals.hpp"
#include "FrontEndPendingTextureData.hpp"
#include "SceneValueQueue.hpp"
#include "ScenePreviewDataQueue.hpp"
#include "FrontEndAnmEmission.hpp"
#include "PixelFormats.hpp"
#include "ReplayScanWorker.hpp"
#include "SupervisorFlags.hpp"
#include "ResultScreen.hpp"
#include "ScoreData.hpp"
#include "SceneData.hpp"
#include "ZunTimer.hpp"
#include <time.h>

namespace th095
{

i32 __fastcall GetAnmFormat(i32 format);

inline void SceneAnmVmIdArray::SetInterrupt(i32 index, i32 interrupt)
{
    FRONT_END_ANM_MANAGER->SetInterrupt(this->values[index], interrupt);
}

extern u8 g_SceneTextBuffer[0x40];
extern u32 g_SceneGroupColors[11];
extern u32 g_SceneLockedTransitionColor;
extern u32 g_SceneLockedInitialColor;

void __fastcall LoadSceneSelectionAssets(void *unused);

void __cdecl SceneWriteText(AnmManager *manager,
                            AnmVm *vm, u32 color, u32 shadowColor,
                            const char *text);

} // namespace th095
