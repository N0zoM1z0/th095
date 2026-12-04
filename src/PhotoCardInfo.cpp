#include "AnmManager.hpp"
#include "AsciiManager.hpp"
#include "PhotoCardInfo.hpp"
#include "PhotoStage.hpp"
#include "PhotoGamePlayer.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "AnmVmId.hpp"
#include "utils.hpp"

#include <string.h>

namespace th095
{

DIFFABLE_STATIC(PhotoCardInfo *, g_PhotoCardInfo);

static __forceinline void CreatePhotoCardBackgroundVm(
    PhotoCardInfo *cardInfo)
{
    Float3 position;
    position.x = 0.0f;
    position.y = 0.0f;
    position.z = 0.0f;
    *reinterpret_cast<AnmVmId *>(&cardInfo->backgroundVmId) =
        g_AsciiManager.asciiAnm->CreateVmAtWorld(1, &position);
}

static __forceinline void CreatePhotoCardTextVm(
    PhotoCardInfo *cardInfo)
{
    Float3 position;
    position.x = 0.0f;
    position.y = 0.0f;
    position.z = 0.0f;
    *reinterpret_cast<AnmVmId *>(&cardInfo->textVmId) =
        g_Supervisor.textAnm->CreateVmAtWorld(0x1e, &position);
}

// FUNCTION: TH095 0x00408610.
PhotoCardInfo::PhotoCardInfo()
{
    utils::DebugPrint("initialize CardInf\n");
    memset(this, 0, sizeof(PhotoCardInfo));
    g_PhotoCardInfo = this;
}

// FUNCTION: TH095 0x00408670.
i32 PhotoCardInfo::Initialize(char *encodedText)
{
    for (i32 index = 0; index < 0x30; ++index)
    {
        this->text[index] = encodedText[index] ^ 0xaa;
    }

    CreatePhotoCardBackgroundVm(this);
    CreatePhotoCardTextVm(this);

    g_AnmManager->DrawTextRight(
        g_AnmManager->GetVm(
            *reinterpret_cast<AnmVmId *>(&this->textVmId)),
        0xffffff, 0, this->text);
    this->savedScreenFadeColor = g_Supervisor.backbufferClearColor;
    return 0;
}

// FUNCTION: TH095 0x00408760.
PhotoCardInfo::~PhotoCardInfo()
{
    utils::DebugPrint("shutdown CardInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    g_AnmManager->MarkVmForDeletion(
        *reinterpret_cast<AnmVmId *>(&this->backgroundVmId));
    g_AnmManager->MarkVmForDeletion(
        *reinterpret_cast<AnmVmId *>(&this->textVmId));
    g_PhotoCardInfo = NULL;
}

// FUNCTION: TH095 0x004087D0.
i32 PhotoCardInfo::BeginFinishing()
{
    g_AnmManager->SetInterrupt(
        *reinterpret_cast<AnmVmId *>(&this->backgroundVmId), 1);
    g_AnmManager->SetInterrupt(
        *reinterpret_cast<AnmVmId *>(&this->textVmId), 1);
    this->state = PHOTO_CARD_INFO_STATE_FINISHING;
    this->timer = 0;
    g_Supervisor.backbufferClearColor = this->savedScreenFadeColor;
    return 0;
}

// FUNCTION: TH095 0x00408850.
PhotoCardInfo *__fastcall PhotoCardInfo::Create(char *encodedText)
{
    ChainElem *elem;
    PhotoCardInfo *cardInfo;

    cardInfo = new PhotoCardInfo();
    if (cardInfo->Initialize(encodedText) != 0)
    {
        goto failure;
    }

    elem = g_Chain.CreateElem(PhotoCardInfo::OnUpdate);
    elem->arg = cardInfo;
    g_Chain.AddToCalcChain(elem, 0x10);
    cardInfo->calcChain = elem;

    elem = g_Chain.CreateElem(PhotoCardInfo::OnDraw);
    elem->arg = cardInfo;
    g_Chain.AddToDrawChain(elem, 0x13);
    cardInfo->drawChain = elem;
    return cardInfo;

failure:
    if (cardInfo != NULL)
    {
        delete cardInfo;
        cardInfo = NULL;
    }
    return NULL;
}

// FUNCTION: TH095 0x00408990.
void PhotoCardInfo::Destroy()
{
    PhotoCardInfo *cardInfo = this;
    if (cardInfo != NULL)
    {
        delete cardInfo;
        cardInfo = NULL;
    }
}

// FUNCTION: TH095 0x004089F0.
ChainCallbackResult PhotoCardInfo::Update()
{
    switch (this->state)
    {
    case PHOTO_CARD_INFO_STATE_FINISHING:
        if (this->timer > 0x28)
        {
            return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
        }
        break;
    }

    if (this->state != PHOTO_CARD_INFO_STATE_FINISHING && this->timer >= 0x3c)
    {
        if (g_Supervisor.backbufferClearColor != 0)
        {
            this->savedScreenFadeColor = g_Supervisor.backbufferClearColor;
        }
        g_Supervisor.backbufferClearColor = 0;
    }

    i32 alpha = 0xff;
    if (g_PhotoStageState->firstCaptureFrame != 0)
    {
        if (g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->backgroundVmId)) != NULL)
        {
            g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->backgroundVmId))
                ->drawEnabled = 0;
        }
        if (g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->textVmId)) != NULL)
        {
            g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->textVmId))
                ->drawEnabled = 0;
        }
    }
    else
    {
        if (g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->backgroundVmId)) != NULL)
        {
            g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->backgroundVmId))
                ->drawEnabled = 1;
        }
        if (g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->textVmId)) != NULL)
        {
            g_AnmManager->GetVm(
                *reinterpret_cast<AnmVmId *>(&this->textVmId))
                ->drawEnabled = 1;
        }

        if (g_RuntimePlayerOwner->playerPosition.y < 64.0f)
        {
            alpha = 0x40;
        }
        else if (g_RuntimePlayerOwner->playerPosition.y < 128.0f)
        {
            alpha =
                ((u32)(g_RuntimePlayerOwner->playerPosition.y - 64.0f) * 0xbf >> 6) +
                0x40;
        }
    }

    if (g_AnmManager->GetVm(
            *reinterpret_cast<AnmVmId *>(&this->backgroundVmId)) != NULL)
    {
        g_AnmManager->GetVm(
            *reinterpret_cast<AnmVmId *>(&this->backgroundVmId))
            ->color1.a = alpha;
    }
    if (g_AnmManager->GetVm(
            *reinterpret_cast<AnmVmId *>(&this->textVmId)) != NULL)
    {
        g_AnmManager->GetVm(
            *reinterpret_cast<AnmVmId *>(&this->textVmId))
            ->color1.a = alpha;
    }
    this->timer.Tick();
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00408C50.
ChainCallbackResult PhotoCardInfo::Draw()
{
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00408C60.
ChainCallbackResult __fastcall PhotoCardInfo::OnUpdate(void *argument)
{
    if (g_RuntimeGlobalStateOwner->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_RuntimeGlobalStateOwner->photoTransitionActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoCardInfo *>(argument)->Update();
}

// FUNCTION: TH095 0x00408CB0.
ChainCallbackResult __fastcall PhotoCardInfo::OnDraw(void *argument)
{
    if (g_RuntimeGlobalStateOwner->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoCardInfo *>(argument)->Draw();
}

} // namespace th095
