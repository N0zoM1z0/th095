#include "AnmManager.hpp"
#include "AsciiManager.hpp"
#include "AsciiAnmScript.hpp"
#include "TextAnmScript.hpp"
#include "PhotoCardInfo.hpp"
#include "PhotoStage.hpp"
#include "PhotoGamePlayer.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "utils.hpp"
#include "ZunColor.hpp"

#include <string.h>

namespace th095
{

enum
{
    // The scene data stores card names XORed with this byte.
    PHOTO_CARD_TEXT_XOR_KEY = 0xaa,
    // The screen stops being cleared once the intro has covered it.
    PHOTO_CARD_INTRO_FRAMES = 60,
    PHOTO_CARD_FINISHING_FRAMES = 40,
};

DIFFABLE_STATIC(PhotoCardInfo *, g_PhotoCardInfo);

static __forceinline void CreatePhotoCardBackgroundVm(
    PhotoCardInfo *cardInfo)
{
    Float3 position;
    position.x = 0.0f;
    position.y = 0.0f;
    position.z = 0.0f;
    cardInfo->backgroundVmId = g_AsciiManager.asciiAnm->CreateVmAtWorld(
        ASCII_ANM_SCRIPT_CARD_BANNER, &position);
}

static __forceinline void CreatePhotoCardTextVm(
    PhotoCardInfo *cardInfo)
{
    Float3 position;
    position.x = 0.0f;
    position.y = 0.0f;
    position.z = 0.0f;
    cardInfo->textVmId = g_Supervisor.textAnm->CreateVmAtWorld(
        TEXT_ANM_SCRIPT_CARD_CAPTION, &position);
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
    for (i32 index = 0; index < PHOTO_CARD_TEXT_SIZE; ++index)
    {
        this->text[index] = encodedText[index] ^ PHOTO_CARD_TEXT_XOR_KEY;
    }

    CreatePhotoCardBackgroundVm(this);
    CreatePhotoCardTextVm(this);

    g_AnmManager->DrawTextRight(
        g_AnmManager->GetVm(this->textVmId),
        COLOR_TEXT_WHITE, 0, this->text);
    this->savedScreenFadeColor = g_Supervisor.backbufferClearColor;
    return 0;
}

// FUNCTION: TH095 0x00408760.
PhotoCardInfo::~PhotoCardInfo()
{
    utils::DebugPrint("shutdown CardInf\n");
    g_Chain.Cut(this->calcChain);
    g_Chain.Cut(this->drawChain);
    g_AnmManager->MarkVmForDeletion(this->backgroundVmId);
    g_AnmManager->MarkVmForDeletion(this->textVmId);
    g_PhotoCardInfo = NULL;
}

// FUNCTION: TH095 0x004087D0.
i32 PhotoCardInfo::BeginFinishing()
{
    g_AnmManager->SetInterrupt(this->backgroundVmId, ASCII_ANM_CARD_BANNER_FINISH);
    g_AnmManager->SetInterrupt(this->textVmId, TEXT_ANM_CARD_CAPTION_FINISH);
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
    g_Chain.AddToCalcChain(elem, CHAIN_CALC_PHOTO_CARD);
    cardInfo->calcChain = elem;

    elem = g_Chain.CreateElem(PhotoCardInfo::OnDraw);
    elem->arg = cardInfo;
    g_Chain.AddToDrawChain(elem, CHAIN_DRAW_PHOTO_CARD);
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
        if (this->timer > PHOTO_CARD_FINISHING_FRAMES)
        {
            return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
        }
        break;
    }

    if (this->state != PHOTO_CARD_INFO_STATE_FINISHING && this->timer >= PHOTO_CARD_INTRO_FRAMES)
    {
        if (g_Supervisor.backbufferClearColor != 0)
        {
            this->savedScreenFadeColor = g_Supervisor.backbufferClearColor;
        }
        g_Supervisor.backbufferClearColor = 0;
    }

    i32 alpha = PHOTO_HUD_OPAQUE_ALPHA;
    if (g_PhotoStage->firstCaptureFrame != 0)
    {
        if (g_AnmManager->GetVm(this->backgroundVmId) != NULL)
        {
            g_AnmManager->GetVm(this->backgroundVmId)
                ->drawEnabled = 0;
        }
        if (g_AnmManager->GetVm(this->textVmId) != NULL)
        {
            g_AnmManager->GetVm(this->textVmId)
                ->drawEnabled = 0;
        }
    }
    else
    {
        if (g_AnmManager->GetVm(this->backgroundVmId) != NULL)
        {
            g_AnmManager->GetVm(this->backgroundVmId)
                ->drawEnabled = 1;
        }
        if (g_AnmManager->GetVm(this->textVmId) != NULL)
        {
            g_AnmManager->GetVm(this->textVmId)
                ->drawEnabled = 1;
        }

        if (g_PhotoPlayer->playerPosition.y < PHOTO_HUD_DIMMED_Y)
        {
            alpha = PHOTO_HUD_DIMMED_ALPHA;
        }
        else if (g_PhotoPlayer->playerPosition.y < PHOTO_HUD_OPAQUE_Y)
        {
            alpha =
                ((u32)(g_PhotoPlayer->playerPosition.y - PHOTO_HUD_DIMMED_Y) *
                     (PHOTO_HUD_OPAQUE_ALPHA - PHOTO_HUD_DIMMED_ALPHA) >>
                 PHOTO_HUD_FADE_SHIFT) +
                PHOTO_HUD_DIMMED_ALPHA;
        }
    }

    if (g_AnmManager->GetVm(this->backgroundVmId) != NULL)
    {
        g_AnmManager->GetVm(this->backgroundVmId)
            ->color1.a = alpha;
    }
    if (g_AnmManager->GetVm(this->textVmId) != NULL)
    {
        g_AnmManager->GetVm(this->textVmId)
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
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    if (g_ActivePhotoGameTask->photoTransitionActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoCardInfo *>(argument)->Update();
}

// FUNCTION: TH095 0x00408CB0.
ChainCallbackResult __fastcall PhotoCardInfo::OnDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return static_cast<PhotoCardInfo *>(argument)->Draw();
}

} // namespace th095
