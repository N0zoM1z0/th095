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

// The best-scoring photo is tinted, and more strongly when it beats the record.
enum
{
    PHOTO_OVERLAY_COLOR = 0xffffffff,
    PHOTO_OVERLAY_RECORD_COLOR = 0xffffff00,
    PHOTO_OVERLAY_BEST_COLOR = 0xffffe080,
};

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
    i32 slot;
    i32 photo;
    i32 shownIndex;
    i32 scan;
    i32 bestSlot;
    i32 bestScore;

    bestSlot = 0;
    bestScore = 0;
    for (scan = 0; scan < PHOTO_STAGE_CAPTURE_SLOT_COUNT;
         ++scan)
    {
        if (bestScore <
            this->slots[scan].score)
        {
            bestScore =
                this->slots[scan].score;
            bestSlot = scan;
        }
    }

    for (shownIndex = 0; shownIndex < PHOTO_STAGE_DISPLAY_VM_COUNT;
         ++shownIndex)
        this->displayVms[shownIndex].Draw();

    for (photo = 0; photo < PHOTO_STAGE_CAPTURE_SLOT_COUNT; ++photo)
    {
        for (slot = 0; slot < PHOTO_STAGE_SLOT_LAYER_COUNT; ++slot)
        {
            if (bestSlot != photo)
                this->slots[photo]
                    .overlayVms[slot].color1.color =
                    PHOTO_OVERLAY_COLOR;
            else if (this->slots[photo].score >=
                     g_ResultSaveData->scoreEntries[
                         g_ActivePhotoGameTask->bestShotIndex].scoreBreakdown.finalScore)
                this->slots[photo]
                    .overlayVms[slot].color1.color =
                    PHOTO_OVERLAY_RECORD_COLOR;
            else
                this->slots[photo]
                    .overlayVms[slot].color1.color =
                    PHOTO_OVERLAY_BEST_COLOR;

            // Target source keeps the repeated indexed expression. Hoisting a
            // VM pointer shortens the body and creates a seventh local.
            this->slots[photo]
                .overlayVms[slot].Draw();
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
    PhotoStage *manager;
    ChainElem *element;

    manager = new PhotoStage();
    if (manager->Initialize() != ZUN_SUCCESS)
    {
        goto create_error;
    }

    element = g_Chain.CreateElem(PhotoStage::OnUpdate);
    element->arg = manager;
    g_Chain.AddToCalcChain(element, CHAIN_CALC_PHOTO_STAGE);
    manager->calcChain = element;

    element = g_Chain.CreateElem(PhotoStage::OnDraw);
    element->arg = manager;
    g_Chain.AddToDrawChain(element, CHAIN_DRAW_PHOTO_STAGE);
    manager->drawChain = element;
    return manager;

create_error:
    if (manager != NULL)
    {
        delete manager;
        manager = NULL;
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
        return ZUN_ERROR;
    }
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x0042AAD0.
i32 ReleasePhotoAnm()
{
    g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_PHOTO_OVERLAY);
    return 0;
}

} // namespace th095
