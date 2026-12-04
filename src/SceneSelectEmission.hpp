// ANM call declarations used by the pinned front-end comparisons.
#ifndef TH095_SCENE_SELECT_HPP
#define TH095_SCENE_SELECT_HPP

#include "Global.hpp"
#include "FrontEndGlobals.hpp"
#include "FrontEndPendingTextureData.hpp"
#include "SceneValueQueue.hpp"
#include "ScenePreviewDataQueue.hpp"
#include "SceneMenuVmIds.hpp"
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

struct SceneAnmManagerView
{
    void SetInterrupt(AnmVmId id, i32 interrupt);
    void SetInterrupt(SceneAnmVmId id, i32 interrupt);
    AnmVm *GetVm(SceneAnmVmId id);
    void MarkVmForDeletion(SceneAnmVmId id);
};

extern SceneAnmManagerView *g_SceneAnmManager;

i32 __fastcall GetAnmFormat(i32 format);

struct SceneAnmLoadedView
{
    SceneAnmVmId CreateVm(i32 scriptIndex, i32 renderMode);
};

inline void SceneAnmVmIdArray::SetInterrupt(i32 index, i32 interrupt)
{
    g_SceneAnmManager->SetInterrupt(this->values[index], interrupt);
}

// The controller constructor clears raw handle storage with the rest of the
// allocation. Constructed AnmVmId fields add four initializations. Preserve
// the original by-value argument lowering when passing the stored bits from
// the preview slots to the ANM manager in the pinned comparison build.
#define SCENE_MENU_AUX_HANDLE(stored) (reinterpret_cast<AnmVmId &>(stored))

#define SCENE_DETAIL_MANAGER g_SceneAnmManager

extern u8 g_SceneTextBuffer[0x40];
extern u32 g_SceneGroupColors[11];
extern u32 g_SceneLockedTransitionColor;
extern u32 g_SceneLockedInitialColor;

void __fastcall LoadSceneSelectionAssets(void *unused);

struct AnmManager;

void __cdecl SceneWriteText(AnmManager *manager,
                            AnmVm *vm, u32 color, u32 shadowColor,
                            const char *text);

} // namespace th095

#endif
