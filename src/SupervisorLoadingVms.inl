// File-local scripts in nowloading.anm (preload slot 2).
enum LoadingAnmScript
{
    LOADING_ANM_SCRIPT_PRAYER_TEXT = 0,
    LOADING_ANM_SCRIPT_NOW_LOADING_TEXT = 1,
    LOADING_ANM_SCRIPT_ROTATING_FLOWER = 2,
};

enum LoadingAnmInterrupt
{
    LOADING_ANM_INTERRUPT_FADE_OUT = 1,
    LOADING_ANM_INTERRUPT_REMOVE_NOW = 2,
};

// FUNCTION: TH095 0x00425660.
void Supervisor::SetupLoadingVms(Float3 *position)
{
    if (this->loadingScreenState == SUPERVISOR_LOADING_SCREEN_INACTIVE)
    {
        static_cast<AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_PRAYER_TEXT]) =
            this->loadingAnm->CreateVm(LOADING_ANM_SCRIPT_PRAYER_TEXT, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
        static_cast<AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_NOW_LOADING_TEXT]) =
            this->loadingAnm->CreateVm(LOADING_ANM_SCRIPT_NOW_LOADING_TEXT, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
        static_cast<AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_FLOWER]) =
            this->loadingAnm->CreateVm(LOADING_ANM_SCRIPT_ROTATING_FLOWER, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
        this->loadingScreenState = SUPERVISOR_LOADING_SCREEN_VMS_ACTIVE;
        g_AnmManager->SetPosition(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_PRAYER_TEXT]),
            position);
        g_AnmManager->SetPosition(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_NOW_LOADING_TEXT]),
            position);
        g_AnmManager->SetPosition(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_FLOWER]),
            position);
    }
}

// FUNCTION: TH095 0x00425730.
void Supervisor::HideLoadingVms()
{
    if (this->loadingScreenState == SUPERVISOR_LOADING_SCREEN_VMS_ACTIVE)
    {
        g_AnmManager->SetInterrupt(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_PRAYER_TEXT]),
            LOADING_ANM_INTERRUPT_FADE_OUT);
        g_AnmManager->SetInterrupt(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_NOW_LOADING_TEXT]),
            LOADING_ANM_INTERRUPT_FADE_OUT);
        g_AnmManager->SetInterrupt(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_FLOWER]),
            LOADING_ANM_INTERRUPT_FADE_OUT);
        g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_PRAYER_TEXT] = AnmVmId();
        g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_NOW_LOADING_TEXT] = AnmVmId();
        g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_FLOWER] = AnmVmId();
        this->loadingScreenState = SUPERVISOR_LOADING_SCREEN_INACTIVE;
    }
    if (g_SupervisorScreenEffect != NULL)
    {
        g_SupervisorScreenEffect = NULL;
    }
}

// FUNCTION: TH095 0x004257E0.
void Supervisor::BeginLoadingCompletion()
{
    if (this->loadingScreenState == SUPERVISOR_LOADING_SCREEN_VMS_ACTIVE)
    {
        g_AnmManager->SetInterrupt(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_PRAYER_TEXT]),
            LOADING_ANM_INTERRUPT_REMOVE_NOW);
        g_AnmManager->SetInterrupt(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_NOW_LOADING_TEXT]),
            LOADING_ANM_INTERRUPT_REMOVE_NOW);
        g_AnmManager->SetInterrupt(
            static_cast<const AnmVmIdStorage &>(g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_FLOWER]),
            LOADING_ANM_INTERRUPT_REMOVE_NOW);
        g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_PRAYER_TEXT] = AnmVmId();
        g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_NOW_LOADING_TEXT] = AnmVmId();
        g_SupervisorLoadingVms[SUPERVISOR_LOADING_VM_FLOWER] = AnmVmId();
        this->loadingScreenState = SUPERVISOR_LOADING_SCREEN_COMPLETION_START;
    }
    if (g_SupervisorScreenEffect != NULL)
    {
        g_SupervisorScreenEffect = NULL;
    }
}
