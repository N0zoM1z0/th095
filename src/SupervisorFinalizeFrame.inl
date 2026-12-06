// Shared FPS frame-count producer; Main supplies the ANM/locking bindings.
// The receiver owns the count and lane-5 lock; the frameskip configuration is
// read from the global Supervisor, as in target 0x00423840.
ChainCallbackResult __fastcall Supervisor::FinalizeFrame(void *argument)
{
    g_AnmManager->FlushVertexBuffer();
    static_cast<Supervisor *>(argument)->EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
    static_cast<Supervisor *>(argument)->criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]++;
    static_cast<Supervisor *>(argument)->fpsFrameCount += g_Supervisor.config.frameskipConfig + 1;
    static_cast<Supervisor *>(argument)->LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
    static_cast<Supervisor *>(argument)->criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]--;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}
