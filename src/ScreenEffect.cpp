#define WIN32_LEAN_AND_MEAN
#include "AnmManager.hpp"
#include "Chain.hpp"
#include "diffbuild.hpp"
#include "Rng.hpp"
#include "PhotoGameTask.hpp"
#include "ScreenEffect.hpp"
#include "ZunColor.hpp"
#include "ZunTimer.hpp"

#include <windows.h>
#include <d3d8.h>
#include <stddef.h>

namespace th095
{

DIFFABLE_STATIC(int, g_ScreenEffectCounter);

enum ScreenShakeOffsetChoice
{
    SCREEN_SHAKE_OFFSET_ZERO = 0,
    SCREEN_SHAKE_OFFSET_AS_IS = 1,
    SCREEN_SHAKE_OFFSET_NEGATED = 2,
};

static const u32 SCREEN_SHAKE_OFFSET_CHOICE_COUNT = 3;

static __forceinline int ScreenEffectEitherFlag(int first, int second)
{
    return first | second;
}

// FUNCTION: TH095 0x00436760; TH08 0x0045B020 is the source-shape oracle.
void ScreenEffect::Clear(unsigned int color)
{
    g_Supervisor.d3dDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, color, 1.0f, 0);
    if (g_Supervisor.d3dDevice->Present(NULL, NULL, NULL, NULL) < 0)
        g_Supervisor.d3dDevice->Reset(&g_Supervisor.presentParameters);
    g_Supervisor.d3dDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, color, 1.0f, 0);
    if (g_Supervisor.d3dDevice->Present(NULL, NULL, NULL, NULL) < 0)
        g_Supervisor.d3dDevice->Reset(&g_Supervisor.presentParameters);
}

// FUNCTION: TH095 0x00436820; TH08 0x0045B0E0 is the source-shape oracle.
void ScreenEffect::SetViewport(unsigned int clearColor)
{
    if (g_AnmManager != NULL)
        g_AnmManager->FlushVertexBuffer();
    g_Supervisor.viewport.X = 0;
    g_Supervisor.viewport.Y = 0;
    g_Supervisor.viewport.Width = 640;
    g_Supervisor.viewport.Height = 480;
    g_Supervisor.viewport.MinZ = 0.0f;
    g_Supervisor.viewport.MaxZ = 1.0f;
    g_Supervisor.d3dDevice->SetViewport(&g_Supervisor.viewport);
    ScreenEffect::Clear(clearColor);
}

// Cast at the callback boundary without introducing a second receiver home.
#define screenEffect (static_cast<ScreenEffect *>(argument))

// FUNCTION: TH095 0x004368A0; TH08 0x0045B160 is the source-shape oracle.
ChainCallbackResult __fastcall ScreenEffect::CalcFadeIn(void *argument)
{
    if (screenEffect->duration != 0)
    {
        // Operand order is target-visible in x87 codegen under VC7.1.
        screenEffect->overlayAlpha =
            (int)(255.0f - (((float)screenEffect->timer * 255.0f) / screenEffect->duration));
        if (screenEffect->overlayAlpha < 0)
            screenEffect->overlayAlpha = 0;
    }
    if (screenEffect->timer >= screenEffect->duration)
        return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
    screenEffect->timer++;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00436D20; TH08 0x0045B800 is the source-shape oracle.
ChainCallbackResult __fastcall ScreenEffect::CalcFadeHold(void *argument)
{
    if (screenEffect->fadeReleaseRequested == 0)
    {
        if (screenEffect->duration != 0 && screenEffect->timer <= screenEffect->duration)
            screenEffect->overlayAlpha =
                (int)(((float)screenEffect->timer * 128.0f) / screenEffect->duration);
    }
    else
    {
        if (screenEffect->timer <= 8)
            screenEffect->overlayAlpha =
                128 - (int)(((float)screenEffect->timer * 128.0f) / 8.0f);
        else
            return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
    }
    screenEffect->timer++;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00437050; TH08 0x0045BB50 is the source-shape oracle.
ChainCallbackResult __fastcall ScreenEffect::DrawFullFade(void *argument)
{
    ScreenEffectRect rect = {0.0f, 0.0f, 640.0f, 480.0f};
    g_AnmManager->FlushVertexBuffer();
    g_Supervisor.viewport.X = 0;
    g_Supervisor.viewport.Y = 0;
    g_Supervisor.viewport.Width = 640;
    g_Supervisor.viewport.Height = 480;
    g_Supervisor.d3dDevice->SetViewport(&g_Supervisor.viewport);
    // Fade draws OR in the alpha; they do not clear the caller's top byte.
    ScreenEffect::DrawSquare(
        &rect, (static_cast<u32>(screenEffect->overlayAlpha) << 24) | screenEffect->rawParameter0);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x004370F0; TH08 0x0045BBF0 is the source-shape oracle.
ChainCallbackResult __fastcall ScreenEffect::DrawPartialFade(void *argument)
{
    ScreenEffectRect rect = {0.0f, 0.0f, 640.0f, 480.0f};
    ScreenEffect::DrawSquare(
        &rect, (static_cast<u32>(screenEffect->overlayAlpha) << 24) | screenEffect->rawParameter0);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00437140; TH08 0x0045BC40 is the source-shape oracle.
ChainCallbackResult __fastcall ScreenEffect::DrawArcadeFade(void *argument)
{
    ScreenEffectRect rect = {32.0f, 16.0f, 416.0f, 464.0f};
    ScreenEffect::DrawSquare(
        &rect, (static_cast<u32>(screenEffect->overlayAlpha) << 24) | screenEffect->rawParameter0);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00437280; TH08 0x0045BD70 is the source-shape oracle.
ChainCallbackResult __fastcall ScreenEffect::DrawArcadePulse(void *argument)
{
    // TH095 deliberately shifts this rectangle right relative to TH08.
    ScreenEffectRect rect = {128.0f, 16.0f, 512.0f, 464.0f};
    // Unlike the fade draws, the pulse replaces the color's stored alpha.
    ScreenEffect::DrawSquare(
        &rect, COLOR_SET_ALPHA(screenEffect->arcadePulseColor,
                               static_cast<u32>(screenEffect->overlayAlpha)));
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}


// FUNCTION: TH095 0x00436CA0. TH095 removes TH08's menu/retry gate and
// leaves timer advancement to the owner; this callback only computes alpha.
ChainCallbackResult __fastcall ScreenEffect::CalcFadeOut(void *argument)
{
    if (g_ScreenEffectCounter != 0)
        return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;

    if (screenEffect->duration != 0)
    {
        screenEffect->overlayAlpha =
            (int)(((float)screenEffect->timer * 255.0f) /
                  screenEffect->duration);
        if (screenEffect->overlayAlpha < 0)
            screenEffect->overlayAlpha = 0;
    }

    if (screenEffect->timer >= screenEffect->duration)
        return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00437190.
ChainCallbackResult __fastcall ScreenEffect::CalcArcadePulse(void *argument)
{
    unsigned int alpha =
        (screenEffect->arcadePulseColor >> 24) & 0xff;

    if (g_ScreenEffectCounter != 0)
        return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;

    if (screenEffect->timer < screenEffect->arcadePulseFadeFrames)
    {
        screenEffect->overlayAlpha =
            alpha - (int)(((float)screenEffect->timer * alpha) /
                          screenEffect->arcadePulseFadeFrames);
        if (screenEffect->overlayAlpha < 0)
            screenEffect->overlayAlpha = 0;
    }
    else
    {
        screenEffect->overlayAlpha = 0;
        screenEffect->arcadePulseRepeatCount--;
        if (screenEffect->arcadePulseRepeatCount <= 0)
            return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
        screenEffect->timer = 0;
    }

    screenEffect->timer++;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x004372D0.
ChainCallbackResult __fastcall ScreenEffect::CalcShake(void *argument)
{
    float shakeAmount;

    if (g_ScreenEffectCounter != 0)
        return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;

    if (g_ActivePhotoGameTask != NULL)
    {
        if (ScreenEffectEitherFlag(g_ActivePhotoGameTask->captureActive,
                                   g_ActivePhotoGameTask->gameplayLoadActive) != 0 ||
            g_ActivePhotoGameTask->capturedPhotoActive != 0 ||
            g_ActivePhotoGameTask->resultScreenActive != 0 ||
            g_ActivePhotoGameTask->playerDeathTransitionComplete != 0 ||
            g_ActivePhotoGameTask->photoLimitTransitionComplete != 0)
            return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    else
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    screenEffect->timer++;
    if (screenEffect->timer >= screenEffect->duration)
        return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;

    shakeAmount =
        (float)(screenEffect->rawParameter1 - screenEffect->rawParameter0) *
        (float)screenEffect->timer;
    shakeAmount = shakeAmount / screenEffect->duration;
    shakeAmount = (float)screenEffect->rawParameter0 + shakeAmount;

    switch (g_Rng.GetRandomU32InRange(SCREEN_SHAKE_OFFSET_CHOICE_COUNT))
    {
    case SCREEN_SHAKE_OFFSET_ZERO:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.x = 0.0f;
        break;
    case SCREEN_SHAKE_OFFSET_AS_IS:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.x = shakeAmount;
        break;
    case SCREEN_SHAKE_OFFSET_NEGATED:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.x = -shakeAmount;
        break;
    }

    switch (g_Rng.GetRandomU32InRange(SCREEN_SHAKE_OFFSET_CHOICE_COUNT))
    {
    case SCREEN_SHAKE_OFFSET_ZERO:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.y = 0.0f;
        break;
    case SCREEN_SHAKE_OFFSET_AS_IS:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.y = shakeAmount;
        break;
    case SCREEN_SHAKE_OFFSET_NEGATED:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.y = -shakeAmount;
        break;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x004374B0.
ChainCallbackResult __fastcall ScreenEffect::CalcShakeEnvelope(void *argument)
{
    float shakeAmount;

    if (g_ScreenEffectCounter != 0)
        return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;

    if (g_ActivePhotoGameTask != NULL)
    {
        if (ScreenEffectEitherFlag(g_ActivePhotoGameTask->captureActive,
                                   g_ActivePhotoGameTask->gameplayLoadActive) != 0 ||
            g_ActivePhotoGameTask->capturedPhotoActive != 0 ||
            g_ActivePhotoGameTask->resultScreenActive != 0 ||
            g_ActivePhotoGameTask->playerDeathTransitionComplete != 0 ||
            g_ActivePhotoGameTask->photoLimitTransitionComplete != 0)
            return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    else
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    screenEffect->timer++;
    if (screenEffect->timer < screenEffect->shakeEnvelopeRampUpFrames)
    {
        shakeAmount =
            (float)screenEffect->timer / screenEffect->shakeEnvelopeRampUpFrames;
    }
    else if (screenEffect->timer <
             screenEffect->shakeEnvelopeRampUpFrames + screenEffect->shakeEnvelopeHoldFrames)
    {
        shakeAmount = 1.0f;
    }
    else
    {
        if (screenEffect->timer < screenEffect->shakeEnvelopeRampUpFrames +
                                      screenEffect->shakeEnvelopeHoldFrames +
                                      screenEffect->shakeEnvelopeRampDownFrames)
        {
            shakeAmount =
                ((float)(unsigned int)(screenEffect->shakeEnvelopeRampUpFrames +
                                       screenEffect->shakeEnvelopeHoldFrames +
                                       screenEffect->shakeEnvelopeRampDownFrames) -
                 (float)screenEffect->timer) /
                (unsigned int)screenEffect->shakeEnvelopeRampDownFrames;
        }
        else
        {
            return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
        }
    }

    shakeAmount = (float)screenEffect->shakeEnvelopeAmplitude * shakeAmount;

    switch (g_Rng.GetRandomU32InRange(SCREEN_SHAKE_OFFSET_CHOICE_COUNT))
    {
    case SCREEN_SHAKE_OFFSET_ZERO:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.x = 0.0f;
        break;
    case SCREEN_SHAKE_OFFSET_AS_IS:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.x = shakeAmount;
        break;
    case SCREEN_SHAKE_OFFSET_NEGATED:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.x = -shakeAmount;
        break;
    }

    switch (g_Rng.GetRandomU32InRange(SCREEN_SHAKE_OFFSET_CHOICE_COUNT))
    {
    case SCREEN_SHAKE_OFFSET_ZERO:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.y = 0.0f;
        break;
    case SCREEN_SHAKE_OFFSET_AS_IS:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.y = shakeAmount;
        break;
    case SCREEN_SHAKE_OFFSET_NEGATED:
        g_Supervisor.viewportConfigurations[TH095_SUPERVISOR_VIEWPORT_PLAYFIELD].screenShakeOffset.y = -shakeAmount;
        break;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

#undef screenEffect

// FUNCTION: TH095 0x00437700.
int __fastcall ScreenEffect::InitializeTimer(void *argument)
{
    ZunTimer *timer = &static_cast<ScreenEffect *>(argument)->timer;
    timer->current = 0;
    timer->subFrame = 0.0f;
    timer->previous = -999999;
    return 0;
}

// FUNCTION: TH095 0x00437740.
int __fastcall ScreenEffect::DeleteScreenEffect(void *argument)
{
    static_cast<ScreenEffect *>(argument)->calcChainElement->deletedCallback = NULL;
    g_Chain.Cut(static_cast<ScreenEffect *>(argument)->drawChainElement);
    static_cast<ScreenEffect *>(argument)->drawChainElement = NULL;
    delete static_cast<ScreenEffect *>(argument);
    argument = NULL;
    return 0;
}

} // namespace th095
