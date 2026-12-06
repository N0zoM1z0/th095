#include "Chain.hpp"
#include "AnmResourceSlot.hpp"
#include "GameErrorContext.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoStage.hpp"
#include "ScoreData.hpp"
#include "SupervisorViewportSlot.hpp"
#include "inttypes.hpp"
#include <windows.h>
#include <string.h>

namespace th095
{

PhotoStage *g_PhotoStage;

namespace utils
{
void DebugPrint(char *format, ...);
}

// The two embedded AnmVm arrays supply the slot's construction and unwind work.
// FUNCTION: TH095 0x0042A940.
PhotoStageSlot::PhotoStageSlot()
{
}

// FUNCTION: TH095 0x0042A9C0.
PhotoStageSlot::~PhotoStageSlot()
{
}

// FUNCTION: TH095 0x0042A8A0.
PhotoStage::PhotoStage()
{
    utils::DebugPrint("initialize PhotoInf\n");
    memset(this, 0, sizeof(*this));
    g_PhotoStage = this;
}

// FUNCTION: TH095 0x0042AAF0.
PhotoStage::~PhotoStage()
{
    utils::DebugPrint("shutdown PhotoInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    g_AnmManager->MarkVmsForDeletion(this->anm);
    g_PhotoStage = NULL;
}

// FUNCTION: TH095 0x0042AA30.
ZunResult PhotoStage::Initialize()
{
    this->anm = g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_PHOTO_OVERLAY, "photo.anm");
    if (this->anm == NULL)
    {
        g_GameErrorContext.Log("\x8e\xca\x90\x5e\x83\x66\x81\x5b\x83\x5e\x82\xaa\x8c\xa9\x82\xc2\x82\xa9\x82\xe8\x82\xdc\x82\xb9\x82\xf1\x81\x42" "\x83\x66\x81\x5b\x83\x5e\x82\xaa\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb7\r\n");
        return ZUN_ERROR;
    }
    this->scoreMultiplier = 1.0f;
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x0042C220.
ChainCallbackResult PhotoStage::Draw()
{
    struct DrawLocals
    {
        i32 vmIndex;
        i32 slotIndex;
        i32 displayVmIndex;
        i32 scoreScanIndex;
        i32 bestSlot;
        i32 bestScore;
    } locals;

    locals.bestSlot = 0;
    locals.bestScore = 0;
    for (locals.scoreScanIndex = 0; locals.scoreScanIndex < PHOTO_STAGE_CAPTURE_SLOT_COUNT;
         ++locals.scoreScanIndex)
    {
        if (locals.bestScore <
            this->slots[locals.scoreScanIndex].score)
        {
            locals.bestScore =
                this->slots[locals.scoreScanIndex].score;
            locals.bestSlot = locals.scoreScanIndex;
        }
    }

    for (locals.displayVmIndex = 0; locals.displayVmIndex < 80;
         ++locals.displayVmIndex)
        this->displayVms[locals.displayVmIndex].Draw();

    for (locals.slotIndex = 0; locals.slotIndex < PHOTO_STAGE_CAPTURE_SLOT_COUNT; ++locals.slotIndex)
    {
        for (locals.vmIndex = 0; locals.vmIndex < 6; ++locals.vmIndex)
        {
            if (locals.bestSlot != locals.slotIndex)
                this->slots[locals.slotIndex]
                    .overlayVms[locals.vmIndex].color1.color =
                    0xffffffff;
            else if (this->slots[locals.slotIndex].score >=
                     g_ResultSaveData->scoreEntries[
                         g_ActivePhotoGameTask->bestShotIndex].scoreBreakdown.finalScore)
                this->slots[locals.slotIndex]
                    .overlayVms[locals.vmIndex].color1.color =
                    0xffffff00;
            else
                this->slots[locals.slotIndex]
                    .overlayVms[locals.vmIndex].color1.color =
                    0xffffe080;

            // Target source keeps the repeated indexed expression. Hoisting a
            // VM pointer shortens the body and creates a seventh local.
            this->slots[locals.slotIndex]
                .overlayVms[locals.vmIndex].Draw();
        }
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x0042C410.
ChainCallbackResult __fastcall PhotoStage::OnDraw(void *argument)
{
    g_Supervisor.ConfigureGameplayViewport(TH095_SUPERVISOR_VIEWPORT_FULL_WINDOW);
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoStage *>(argument)->Draw();
}

// FUNCTION: TH095 0x0042ABC0.
PhotoStage *PhotoStage::Create()
{
    struct CreateLocals
    {
        PhotoStage *manager;
        ChainElem *chain;
    } locals;

    locals.manager = new PhotoStage();
    if (locals.manager->Initialize() != ZUN_SUCCESS)
    {
        goto create_error;
    }

    locals.chain = g_Chain.CreateElem(PhotoStage::OnUpdate);
    locals.chain->arg = locals.manager;
    g_Chain.AddToCalcChain(locals.chain, CHAIN_CALC_PHOTO_STAGE);
    locals.manager->calcChain = locals.chain;

    locals.chain = g_Chain.CreateElem(PhotoStage::OnDraw);
    locals.chain->arg = locals.manager;
    g_Chain.AddToDrawChain(locals.chain, CHAIN_DRAW_PHOTO_STAGE);
    locals.manager->drawChain = locals.chain;
    return locals.manager;

create_error:
    if (locals.manager != NULL)
    {
        delete locals.manager;
        locals.manager = NULL;
    }
    return NULL;
}

// FUNCTION: TH095 0x0042AD00.
void PhotoStage::Destroy()
{
    PhotoStage *manager = this;
    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
    }
}

// FUNCTION: TH095 0x0042AA90.
i32 LoadPhotoAnm()
{
    if (g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_PHOTO_OVERLAY, "photo.anm") == NULL)
    {
        g_GameErrorContext.Log("\x8e\xca\x90\x5e\x83\x66\x81\x5b\x83\x5e\x82\xaa\x8c\xa9\x82\xc2\x82\xa9\x82\xe8\x82\xdc\x82\xb9\x82\xf1\x81\x42" "\x83\x66\x81\x5b\x83\x5e\x82\xaa\x89\xf3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb7\r\n");
        return -1;
    }
    return 0;
}

// FUNCTION: TH095 0x0042AAD0.
i32 ReleasePhotoAnm()
{
    g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_PHOTO_OVERLAY);
    return 0;
}

} // namespace th095
