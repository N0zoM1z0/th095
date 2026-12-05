// Shared FPS frame-count producer; Main supplies the ANM/locking bindings.
// The receiver owns the count and lane-5 lock; the frameskip configuration is
// read from the global Supervisor, as in target 0x00423840.
ChainCallbackResult __fastcall Supervisor::FinalizeFrame(void *argument)
{
    g_AnmManager->FlushVertexBuffer();
    static_cast<Supervisor *>(argument)->EnterCriticalSectionWrapper(5);
    static_cast<Supervisor *>(argument)->criticalSectionLockCounts[5]++;
    static_cast<Supervisor *>(argument)->fpsFrameCount += g_Supervisor.config.frameskipConfig + 1;
    static_cast<Supervisor *>(argument)->LeaveCriticalSectionWrapper(5);
    static_cast<Supervisor *>(argument)->criticalSectionLockCounts[5]--;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}
