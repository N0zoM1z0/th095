#include "AsciiManager.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoStage.hpp"
#include "SupervisorViewportSlot.hpp"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace th095
{

enum
{
    ASCII_TEXT_ANM_SLOT = 1,
    ASCII_CAPTURE_ANM_SLOT = 3,
    ASCII_CALC_PRIORITY = 1,
    ASCII_DRAW_HIGH_PRIORITY = 0x15,
    ASCII_DRAW_LOW_PRIORITY = 0x1c,
};

DIFFABLE_STATIC(AsciiManager, g_AsciiManager);
DIFFABLE_STATIC(ChainElem, g_AsciiManagerCalcChain);
DIFFABLE_STATIC(ChainElem, g_AsciiManagerDrawChainLowPrio);
DIFFABLE_STATIC(ChainElem, g_AsciiManagerDrawChainHighPrio);

static __forceinline i32 AsciiEitherFlag(i32 first, i32 second)
{
    return first | second;
}

// FUNCTION: TH095 0x00401000.
ChainCallbackResult __fastcall AsciiManager::OnUpdate(void *argument)
{
    if (g_ActivePhotoGameTask != NULL &&
        AsciiEitherFlag(g_ActivePhotoGameTask->captureActive,
                        g_ActivePhotoGameTask->gameplayLoadActive) != 0 &&
        g_ActivePhotoGameTask->gameplayLoadActive == 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    static_cast<AsciiManager *>(argument)->numStrings = 0;
    static_cast<AsciiManager *>(argument)->numGuiStrings = 0;
    static_cast<AsciiManager *>(argument)->frameCounter++;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00401090.
ChainCallbackResult __fastcall AsciiManager::OnDrawLowPrio(void *argument)
{
    static_cast<AsciiManager *>(argument)->DrawStrings();
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x004010B0.
ChainCallbackResult __fastcall AsciiManager::OnDrawHighPrio(void *argument)
{
    if (g_PhotoStage != NULL &&
        g_PhotoStage->firstCaptureFrame != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    static_cast<AsciiManager *>(argument)->DrawGuiStrings();
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00401D30.
AsciiManager::AsciiManager()
{
}

// FUNCTION: TH095 0x00402010.
AsciiManager::~AsciiManager()
{
}

// Both Reset call sites retain the same VC7.1 inline phase (ASCII Reset
// oracle in BUILD_MATCHING.md); the receiver is the real loaded ANM.
static __forceinline void AsciiInitializeAndSetSpritePhase(
    AnmLoaded *anm, AnmVm *vm, i32 spriteIndex)
{
    u8 compilerStorage[8];
    vm->Initialize();
    vm->anmFile = anm;
    anm->SetSprite(vm, spriteIndex);
}

// FUNCTION: TH095 0x004010F0.
void AsciiManager::Reset()
{
    memset(&this->smallText, 0, sizeof(AnmVm));
    memset(&this->popupText, 0, sizeof(AnmVm));
    memset(&this->largeText, 0, sizeof(AnmVm));
    memset(&this->strings, 0, sizeof(this->strings));
    memset(&this->guiStrings, 0, sizeof(this->guiStrings));
    memset(&this->scorePopups, 0, sizeof(this->scorePopups));
    memset(&this->timePopups, 0, sizeof(this->timePopups));

    this->numStrings = 0;
    this->isGui = 0;
    this->isSelected = 0;
    this->nextScorePopupIndex = 0;
    this->nextTimePopupIndex = 0;
    this->resetOnlyState80b4 = 0;
    this->color.color = 0xffffffff;
    this->scaleX = 1.0f;
    this->scaleY = 1.0f;

    AsciiInitializeAndSetSpritePhase(this->asciiAnm, &this->smallText, 0);
    AsciiInitializeAndSetSpritePhase(this->asciiAnm, &this->largeText, 32);
    this->smallText.position.z = 0.1f;
    this->isSelected = 0;
    this->spaceWidth = 9;
}

// FUNCTION: TH095 0x00401280.
ZunResult AsciiManager::RegisterChain()
{
    AsciiManager *ascii = &g_AsciiManager;

    g_AsciiManagerCalcChain.callback = AsciiManager::OnUpdate;
    g_AsciiManagerCalcChain.addedCallback = NULL;
    g_AsciiManagerCalcChain.deletedCallback = NULL;
    g_AsciiManagerCalcChain.addedCallback = AsciiManager::AddedCallback;
    g_AsciiManagerCalcChain.deletedCallback = AsciiManager::DeletedCallback;
    g_AsciiManagerCalcChain.arg = ascii;
    if (g_Chain.AddToCalcChain(&g_AsciiManagerCalcChain, ASCII_CALC_PRIORITY) != ZUN_SUCCESS)
    {
        return ZUN_ERROR;
    }

    g_AsciiManagerDrawChainLowPrio.callback = AsciiManager::OnDrawLowPrio;
    g_AsciiManagerDrawChainLowPrio.addedCallback = NULL;
    g_AsciiManagerDrawChainLowPrio.deletedCallback = NULL;
    g_AsciiManagerDrawChainLowPrio.arg = ascii;
    g_Chain.AddToDrawChain(&g_AsciiManagerDrawChainLowPrio, ASCII_DRAW_LOW_PRIORITY);

    g_AsciiManagerDrawChainHighPrio.callback = AsciiManager::OnDrawHighPrio;
    g_AsciiManagerDrawChainHighPrio.addedCallback = NULL;
    g_AsciiManagerDrawChainHighPrio.deletedCallback = NULL;
    g_AsciiManagerDrawChainHighPrio.arg = ascii;
    g_Chain.AddToDrawChain(&g_AsciiManagerDrawChainHighPrio, ASCII_DRAW_HIGH_PRIORITY);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00401360.
ZunResult __fastcall AsciiManager::AddedCallback(void *argument)
{
    memset(argument, 0, sizeof(AsciiManager));
    static_cast<AsciiManager *>(argument)->asciiAnm =
        g_AnmManager->PreloadAnm(ASCII_TEXT_ANM_SLOT, "ascii.anm");
    if (static_cast<AsciiManager *>(argument)->asciiAnm == NULL)
    {
        return ZUN_ERROR;
    }

    static_cast<AsciiManager *>(argument)->captureAnm =
        g_AnmManager->PreloadAnm(ASCII_CAPTURE_ANM_SLOT, "capture.anm");
    if (static_cast<AsciiManager *>(argument)->captureAnm == NULL)
    {
        return ZUN_ERROR;
    }

    static_cast<AsciiManager *>(argument)->Reset();
    static_cast<AsciiManager *>(argument)->InitializeVms();
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x004013F0.
ZunResult __fastcall AsciiManager::DeletedCallback(void *)
{
    g_AnmManager->ReleaseAnm(ASCII_TEXT_ANM_SLOT);
    g_AnmManager->ReleaseAnm(ASCII_CAPTURE_ANM_SLOT);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00401420.
void AsciiManager::CutChain()
{
    g_Chain.Cut(&g_AsciiManagerCalcChain);
    g_Chain.Cut(&g_AsciiManagerDrawChainLowPrio);
}

// FUNCTION: TH095 0x00423430.
void AsciiManager::InitializeVms()
{
}

// FUNCTION: TH095 0x00401450.
void AsciiManager::AddString(Float3 *position, const char *string)
{
    AsciiManagerString *nextString;

    if (this->numStrings >= ASCII_MAX_STRINGS)
    {
        return;
    }

    nextString = &this->strings[this->numStrings];
    this->numStrings++;
    strcpy(nextString->text, string);
    nextString->position = *position;
    nextString->color = this->color.color;
    nextString->scaleX = this->scaleX;
    nextString->scaleY = this->scaleY;
    nextString->isGui = this->isGui;
}

// FUNCTION: TH095 0x00401530.
void AsciiManager::AddGuiString(Float3 *position, const char *string)
{
    AsciiManagerString *nextString;

    if (this->numGuiStrings >= ASCII_MAX_GUI_STRINGS)
    {
        return;
    }

    nextString = &this->guiStrings[this->numGuiStrings];
    this->numGuiStrings++;
    strcpy(nextString->text, string);
    nextString->position = *position;
    nextString->color = this->color.color;
    nextString->scaleX = this->scaleX;
    nextString->scaleY = this->scaleY;
    nextString->isGui = this->isGui;
}

// FUNCTION: TH095 0x00401610.
void AsciiManager::AddFormatText(Float3 *position, const char *fmt, ...)
{
    char buffer[512];
    va_list args;

    va_start(args, fmt);
    vsprintf(buffer, fmt, args);
    this->AddString(position, buffer);
    va_end(args);
}

// FUNCTION: TH095 0x00401660.
int AsciiManager::AddGuiFormatText(Float3 *position, const char *fmt, ...)
{
    char buffer[512];
    va_list args;

    va_start(args, fmt);
    vsprintf(buffer, fmt, args);
    this->AddGuiString(position, buffer);
    va_end(args);
    return strlen(buffer);
}

// TH08's direct ancestor retains one unused Float3 in this renderer.  TH095
// preserves the same 12-byte compiler home.  The backing identifiers keep the
// five live locals and that provenance-backed vector in the target VC7.1 order.
#define asciiDrawVector jLocal00
#define asciiDrawSpaceWidth restartCommandProcessingLocal05
#define asciiDrawIndex averagedPanLocal12
#define asciiDrawString iLocal11
#define asciiDrawText commandCursorLocal02
#define asciiDrawIsGui soundIndexLocal01
// FUNCTION: TH095 0x00401700.
void AsciiManager::DrawStrings()
{
    Float3 asciiDrawVector;
    f32 asciiDrawSpaceWidth;
    i32 asciiDrawIndex;
    AsciiManagerString *asciiDrawString;
    u8 *asciiDrawText;
    i32 asciiDrawIsGui = 1;

    asciiDrawString = &this->strings[0];
    this->largeText.visible = true;
    this->largeText.alignmentX = ANM_ALIGNMENT_START;
    this->largeText.alignmentY = ANM_ALIGNMENT_START;

    for (asciiDrawIndex = 0; asciiDrawIndex < this->numStrings; asciiDrawIndex++, asciiDrawString++)
    {
        this->largeText.position = asciiDrawString->position;
        asciiDrawText = reinterpret_cast<u8 *>(asciiDrawString->text);
        this->largeText.scale.x = asciiDrawString->scaleX;
        this->largeText.scale.y = asciiDrawString->scaleY;
        asciiDrawSpaceWidth = this->spaceWidth * asciiDrawString->scaleX;

        if (asciiDrawIsGui != asciiDrawString->isGui)
        {
            asciiDrawIsGui = asciiDrawString->isGui;
            g_AnmManager->FlushVertexBuffer();
            if (asciiDrawIsGui != 0)
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_PLAYFIELD);
            }
            else
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
            }
        }

        while (*asciiDrawText != '\0')
        {
            if (*asciiDrawText == '\n')
            {
                this->largeText.position.y += 14.0f * asciiDrawString->scaleY;
                this->largeText.position.x = asciiDrawString->position.x;
            }
            else if (*asciiDrawText == ' ')
            {
                this->largeText.position.x += asciiDrawSpaceWidth;
            }
            else
            {
                this->largeText.loadedSprite =
                    &this->asciiAnm->sprites[*asciiDrawText - ' '];
                this->largeText.color1.color = asciiDrawString->color;
                g_AnmManager->DrawNoRotation(&this->largeText);
                this->largeText.position.x += asciiDrawSpaceWidth;
            }
            asciiDrawText++;
        }
    }

    if (asciiDrawIsGui != 0)
    {
        g_AnmManager->FlushVertexBuffer();
        g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
    }
}

// FUNCTION: TH095 0x00401920.
void AsciiManager::DrawGuiStrings()
{
    Float3 asciiDrawVector;
    f32 asciiDrawSpaceWidth;
    i32 asciiDrawIndex;
    AsciiManagerString *asciiDrawString;
    u8 *asciiDrawText;
    i32 asciiDrawIsGui = 1;

    asciiDrawString = &this->guiStrings[0];
    this->largeText.visible = true;
    this->largeText.alignmentX = ANM_ALIGNMENT_START;
    this->largeText.alignmentY = ANM_ALIGNMENT_START;

    for (asciiDrawIndex = 0; asciiDrawIndex < this->numGuiStrings; asciiDrawIndex++, asciiDrawString++)
    {
        this->largeText.position = asciiDrawString->position;
        asciiDrawText = reinterpret_cast<u8 *>(asciiDrawString->text);
        this->largeText.scale.x = asciiDrawString->scaleX;
        this->largeText.scale.y = asciiDrawString->scaleY;
        asciiDrawSpaceWidth = this->spaceWidth * asciiDrawString->scaleX;

        if (asciiDrawIsGui != asciiDrawString->isGui)
        {
            asciiDrawIsGui = asciiDrawString->isGui;
            g_AnmManager->FlushVertexBuffer();
            if (asciiDrawIsGui != 0)
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_PLAYFIELD);
            }
            else
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
            }
        }

        while (*asciiDrawText != '\0')
        {
            if (*asciiDrawText == '\n')
            {
                this->largeText.position.y += 14.0f * asciiDrawString->scaleY;
                this->largeText.position.x = asciiDrawString->position.x;
            }
            else if (*asciiDrawText == ' ')
            {
                this->largeText.position.x += asciiDrawSpaceWidth;
            }
            else
            {
                this->largeText.loadedSprite =
                    &this->asciiAnm->sprites[*asciiDrawText - ' '];
                this->largeText.color1.color = asciiDrawString->color;
                if (this->largeText.scale.x != 1.0f)
                {
                    g_AnmManager->DrawNoRotationNoRound(&this->largeText);
                }
                else
                {
                    g_AnmManager->DrawNoRotation(&this->largeText);
                }
                this->largeText.position.x += asciiDrawSpaceWidth;
            }
            asciiDrawText++;
        }
    }

    if (asciiDrawIsGui != 0)
    {
        g_AnmManager->FlushVertexBuffer();
        g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
    }
}

#undef asciiDrawIsGui
#undef asciiDrawText
#undef asciiDrawString
#undef asciiDrawIndex
#undef asciiDrawSpaceWidth
#undef asciiDrawVector

} // namespace th095
