#include "Background.hpp"
#include "AnmResourceSlot.hpp"
#include "utils.hpp"

#include <stdlib.h>
#include <string.h>

namespace th095
{

static __forceinline void FreeBackgroundOwned(void *owned)
{
    free(owned);
}

// VC7 preserves this post-memset reset as a distinct source-shape from the
// ordinary ZunTimer initialization used by other translation units.
static __forceinline void InitializeBackgroundTimerAfterClear(ZunTimer *timer)
{
    timer->current = 0;
    timer->subFrame = 0.0f;
    timer->previous = ZUN_TIMER_NO_PREVIOUS;
}

Background::Background()
{
    utils::DebugPrint("initialize BackGroundInf\n");
    memset(this, 0, sizeof(*this));
    InitializeBackgroundTimerAfterClear(&stageScriptTimer);
    g_Background = this;
}

Background::~Background()
{
    utils::DebugPrint("shutdown BackGroundInf\n");
    g_Chain.Cut(calcChain);
    g_Chain.Cut(drawHighChain);
    g_Chain.Cut(drawLowChain);

    if (stageData != NULL)
        FreeBackgroundOwned(stageData);

    if (g_Supervisor.flags.resultRestartActive == 0)
    {
        if (g_OwnedBackgroundStageDataCache != NULL)
            FreeBackgroundOwned(g_OwnedBackgroundStageDataCache);
        g_OwnedBackgroundStageDataCache = NULL;
    }

    if (stageObjectVms != NULL)
        FreeBackgroundOwned(stageObjectVms);

    if (g_Supervisor.flags.resultRestartActive != 0)
        g_AnmManager->MarkVmsForDeletion(anm);
    else
        g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_STAGE_BACKGROUND);

    g_Background = NULL;
}

// FUNCTION: TH095 0x00402620.
void __fastcall Background::Destroy(Background *background)
{
    Background *ownedBackground = background;

    if (ownedBackground != NULL)
    {
        delete ownedBackground;
        ownedBackground = NULL;
    }
}

} // namespace th095
