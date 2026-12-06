static const u32 ANM_VM_BYPASS_PHOTO_GAME_SUPPRESSION = 1u << 28;

static __forceinline void InitializeResultCapturePhase()
{
    AnmManager *anmManager = g_AnmManager;
    if (anmManager->captureAnmIdx >= 0)
    {
        return;
    }
    anmManager->captureAnmIdx = ANM_RESOURCE_SLOT_PAUSE_AND_RESULTS;
    anmManager->captureSourceX = 0x80;
    anmManager->captureSourceY = 0x10;
    anmManager->captureSourceWidth = 0x180;
    anmManager->captureSourceHeight = 0x1c0;
    anmManager->captureDestinationX = 0;
    anmManager->captureDestinationY = 0;
    anmManager->captureDestinationWidth = 0x80;
    anmManager->captureDestinationHeight = 0x80;
    anmManager->textureCaptureEntryIndex = 0;
}

static inline i32 ReadResultPhotoLimit(const PhotoCameraState *camera)
{
    return camera->photoLimit;
}
