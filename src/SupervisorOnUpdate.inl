static __forceinline void ResetAnmFrameCounters(AnmManager *manager)
{
    manager->scriptsExecutedThisFrame = 0;
    manager->renderStateChangesThisFrame = 0;
    manager->scriptsStartedThisFrame = 0;
    manager->flushesThisFrame = 0;
}

// FUNCTION: TH095 0x00423440.
ChainCallbackResult __fastcall Supervisor::OnUpdate(void *arg)
{
    struct OnUpdateLocals
    {
        i32 replayScanActive;
        ChainCallbackResult result;
    } locals;

#define SUPERVISOR_ARGUMENT reinterpret_cast<Supervisor *>(arg)
    if (SUPERVISOR_ARGUMENT->flags.receivedCloseMsg)
    {
        ReadWorkerSignal(locals.replayScanActive, SUPERVISOR_ARGUMENT->replayScanWorker.active);
        if (locals.replayScanActive == 0)
            return CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS;
    }

    g_SoundPlayer.UpdateFades();
    Controller::GetInput(0);

    g_AnmManager->InvalidateSpriteTextureTransform();
    g_AnmManager->ClearTexture();
    g_AnmManager->ClearColorOp();
    g_AnmManager->InvalidateBlendMode();
    g_AnmManager->ClearZWrite();
    ResetAnmFrameCounters(g_AnmManager);
    g_AnmManager->ClearCameraSettings();
    g_AnmManager->SetMixColorDefault();
    g_AnmManager->screenShakeOffset.x =
        g_AnmManager->screenShakeOffset.y = 0.0f;

    if (g_AnmManager->ServicePreloadedAnims() != ZUN_SUCCESS)
        return CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS;

    g_AnmManager->InvalidateDrawPath();
    if (SUPERVISOR_ARGUMENT->startupThreadState != SUPERVISOR_STARTUP_PHASE_IDLE)
    {
        if (SUPERVISOR_ARGUMENT->startupThreadState == SUPERVISOR_STARTUP_PHASE_FAILED)
            return CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS;
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }

    locals.result = SUPERVISOR_ARGUMENT->UpdateSceneState();
    if (locals.result != CHAIN_CALLBACK_RESULT_CONTINUE)
        return locals.result;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
#undef SUPERVISOR_ARGUMENT
}
