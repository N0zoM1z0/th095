#include "AsciiManager.hpp"
#include "AnmResourceSlot.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"
#include "PhotoStage.hpp"
#include "SupervisorViewportSlot.hpp"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "ZunColor.hpp"

namespace th095
{

// The large font's sprites start after the small ones; both fonts begin at ' '.
enum
{
    ASCII_LARGE_FIRST_SPRITE = 32,
    ASCII_SPACE_WIDTH = 9,
};

#define ASCII_LINE_HEIGHT 14.0f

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
    this->color.color = COLOR_WHITE;
    this->scaleX = 1.0f;
    this->scaleY = 1.0f;

    this->asciiAnm->InitializeAndSetSprite(&this->smallText, 0);
    this->asciiAnm->InitializeAndSetSprite(&this->largeText, ASCII_LARGE_FIRST_SPRITE);
    this->smallText.position.z = 0.1f;
    this->isSelected = 0;
    this->spaceWidth = ASCII_SPACE_WIDTH;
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
    if (g_Chain.AddToCalcChain(&g_AsciiManagerCalcChain, CHAIN_CALC_ASCII) != ZUN_SUCCESS)
    {
        return ZUN_ERROR;
    }

    g_AsciiManagerDrawChainLowPrio.callback = AsciiManager::OnDrawLowPrio;
    g_AsciiManagerDrawChainLowPrio.addedCallback = NULL;
    g_AsciiManagerDrawChainLowPrio.deletedCallback = NULL;
    g_AsciiManagerDrawChainLowPrio.arg = ascii;
    g_Chain.AddToDrawChain(&g_AsciiManagerDrawChainLowPrio, CHAIN_DRAW_ASCII_LOW);

    g_AsciiManagerDrawChainHighPrio.callback = AsciiManager::OnDrawHighPrio;
    g_AsciiManagerDrawChainHighPrio.addedCallback = NULL;
    g_AsciiManagerDrawChainHighPrio.deletedCallback = NULL;
    g_AsciiManagerDrawChainHighPrio.arg = ascii;
    g_Chain.AddToDrawChain(&g_AsciiManagerDrawChainHighPrio, CHAIN_DRAW_ASCII_HIGH);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00401360.
i32 __fastcall AsciiManager::AddedCallback(void *argument)
{
    memset(argument, 0, sizeof(AsciiManager));
    static_cast<AsciiManager *>(argument)->asciiAnm =
        g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_ASCII, "ascii.anm");
    if (static_cast<AsciiManager *>(argument)->asciiAnm == NULL)
    {
        return ZUN_ERROR;
    }

    static_cast<AsciiManager *>(argument)->captureAnm =
        g_AnmManager->PreloadAnm(ANM_RESOURCE_SLOT_ASCII_CAPTURE, "capture.anm");
    if (static_cast<AsciiManager *>(argument)->captureAnm == NULL)
    {
        return ZUN_ERROR;
    }

    static_cast<AsciiManager *>(argument)->Reset();
    static_cast<AsciiManager *>(argument)->InitializeVms();
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x004013F0.
i32 __fastcall AsciiManager::DeletedCallback(void *)
{
    g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_ASCII);
    g_AnmManager->ReleaseAnm(ANM_RESOURCE_SLOT_ASCII_CAPTURE);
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

// TH08's direct ancestor keeps this unused Float3 too; TH095 needs its home.
// FUNCTION: TH095 0x00401700.
void AsciiManager::DrawStrings()
{
    Float3 unused;
    f32 advance;
    i32 index;
    AsciiManagerString *currentString;
    u8 *character;
    i32 isGui = 1;

    currentString = &this->strings[0];
    this->largeText.visible = true;
    this->largeText.alignmentX = ANM_ALIGNMENT_START;
    this->largeText.alignmentY = ANM_ALIGNMENT_START;

    for (index = 0; index < this->numStrings; index++, currentString++)
    {
        this->largeText.position = currentString->position;
        character = reinterpret_cast<u8 *>(currentString->text);
        this->largeText.scale.x = currentString->scaleX;
        this->largeText.scale.y = currentString->scaleY;
        advance = this->spaceWidth * currentString->scaleX;

        if (isGui != currentString->isGui)
        {
            isGui = currentString->isGui;
            g_AnmManager->FlushVertexBuffer();
            if (isGui != 0)
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_PLAYFIELD);
            }
            else
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
            }
        }

        while (*character != '\0')
        {
            if (*character == '\n')
            {
                this->largeText.position.y += ASCII_LINE_HEIGHT * currentString->scaleY;
                this->largeText.position.x = currentString->position.x;
            }
            else if (*character == ' ')
            {
                this->largeText.position.x += advance;
            }
            else
            {
                this->largeText.loadedSprite =
                    &this->asciiAnm->sprites[*character - ' '];
                this->largeText.color1.color = currentString->color;
                g_AnmManager->DrawNoRotation(&this->largeText);
                this->largeText.position.x += advance;
            }
            character++;
        }
    }

    if (isGui != 0)
    {
        g_AnmManager->FlushVertexBuffer();
        g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
    }
}

// FUNCTION: TH095 0x00401920.
void AsciiManager::DrawGuiStrings()
{
    Float3 unused;
    f32 advance;
    i32 index;
    AsciiManagerString *currentString;
    u8 *character;
    i32 isGui = 1;

    currentString = &this->guiStrings[0];
    this->largeText.visible = true;
    this->largeText.alignmentX = ANM_ALIGNMENT_START;
    this->largeText.alignmentY = ANM_ALIGNMENT_START;

    for (index = 0; index < this->numGuiStrings; index++, currentString++)
    {
        this->largeText.position = currentString->position;
        character = reinterpret_cast<u8 *>(currentString->text);
        this->largeText.scale.x = currentString->scaleX;
        this->largeText.scale.y = currentString->scaleY;
        advance = this->spaceWidth * currentString->scaleX;

        if (isGui != currentString->isGui)
        {
            isGui = currentString->isGui;
            g_AnmManager->FlushVertexBuffer();
            if (isGui != 0)
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_PLAYFIELD);
            }
            else
            {
                g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
            }
        }

        while (*character != '\0')
        {
            if (*character == '\n')
            {
                this->largeText.position.y += ASCII_LINE_HEIGHT * currentString->scaleY;
                this->largeText.position.x = currentString->position.x;
            }
            else if (*character == ' ')
            {
                this->largeText.position.x += advance;
            }
            else
            {
                this->largeText.loadedSprite =
                    &this->asciiAnm->sprites[*character - ' '];
                this->largeText.color1.color = currentString->color;
                if (this->largeText.scale.x != 1.0f)
                {
                    g_AnmManager->DrawNoRotationNoRound(&this->largeText);
                }
                else
                {
                    g_AnmManager->DrawNoRotation(&this->largeText);
                }
                this->largeText.position.x += advance;
            }
            character++;
        }
    }

    if (isGui != 0)
    {
        g_AnmManager->FlushVertexBuffer();
        g_Supervisor.ConfigureBackgroundViewport(SUPERVISOR_VIEWPORT_FULL_WINDOW);
    }
}


} // namespace th095
