// FUNCTION: TH095 0x00423D00.
void Supervisor::ReleaseGameManagers()
{
    if (this->frontEndController != NULL)
    {
        this->frontEndController->Destroy();
    }
    this->frontEndController = NULL;

    if (this->photoGameTask != NULL)
    {
        this->photoGameTask->Destroy();
    }
    this->photoGameTask = NULL;
}

// FUNCTION: TH095 0x00425EF0.
ChainCallbackResult Supervisor::UpdateSceneState()
{
    struct
    {
        ReplayManagerMode resultMode;
        ReplayManagerMode replayMode;
    } locals;

    if (this->activeSceneState != this->requestedSceneState)
    {
        this->EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
        this->criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]++;
        this->previousActiveSceneState = this->activeSceneState;
        utils::DebugPrint(
            "scene %d -> %d\r\n", this->activeSceneState, this->requestedSceneState);
        this->backbufferClearColor = 0xff000000;

        switch (this->activeSceneState)
        {
        case SUPERVISOR_SCENE_BOOTSTRAP:
            this->requestedSceneState = SUPERVISOR_STATE_FRONT_END;
            this->frontEndController =
                FrontEndController::Create(FRONT_END_ENTRY_MAIN_MENU);
            if (this->frontEndController == NULL)
            {
                goto failure;
            }
            break;

        case SUPERVISOR_STATE_FRONT_END:
            switch (this->requestedSceneState)
            {
            case SUPERVISOR_STATE_ERROR:
                goto failure;

            case SUPERVISOR_STATE_EXIT:
                this->frontEndController->Destroy();
                this->frontEndController = NULL;
                this->LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
                this->criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]--;
                return CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS;

            case SUPERVISOR_STATE_PHOTO_GAME:
                this->frontEndController->Destroy();
                this->frontEndController = NULL;
                break;

            case SUPERVISOR_STATE_START_REPLAY:
                this->requestedSceneState = SUPERVISOR_STATE_PHOTO_GAME;
                this->frontEndController->Destroy();
                this->frontEndController = NULL;
                break;
            }
            break;

        case SUPERVISOR_STATE_PHOTO_GAME:
            switch (this->requestedSceneState)
            {
            case SUPERVISOR_STATE_EXIT:
                this->photoGameTask->Destroy();
                this->photoGameTask = NULL;
                return CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS;

            case SUPERVISOR_STATE_FRONT_END:
                locals.replayMode = this->photoGameTask->replayMode;
                this->photoGameTask->Destroy();
                this->photoGameTask = NULL;
                this->frontEndController =
                    FrontEndController::Create(
                        locals.replayMode != REPLAY_MANAGER_RECORD
                            ? FRONT_END_ENTRY_REPLAY_BROWSER : FRONT_END_ENTRY_SCENE_SELECT);
                if (this->frontEndController == NULL)
                {
                    goto failure;
                }
                break;

            case SUPERVISOR_STATE_ERROR:
                goto failure;

            case SUPERVISOR_STATE_RETRY_PHOTO_GAME:
                this->photoGameTask->Destroy();
                this->photoGameTask = NULL;
                this->flags.restartPhotoGame = 1;
                this->photoGameTask = PhotoGameTask::Create(REPLAY_MANAGER_RECORD);
                if (this->photoGameTask == NULL)
                {
                    goto failure;
                }
                this->requestedSceneState = SUPERVISOR_STATE_PHOTO_GAME;
                break;

            case SUPERVISOR_STATE_RESTART_PHOTO_GAME:
                locals.resultMode = g_ActivePhotoGameTask->replayMode;
                g_Supervisor.flags.resultRestartActive = 1;
                this->photoGameTask->Destroy();
                this->photoGameTask = NULL;
                this->photoGameTask =
                    PhotoGameTask::Create(locals.resultMode);
                if (this->photoGameTask == NULL)
                {
                    goto failure;
                }
                this->requestedSceneState = SUPERVISOR_STATE_PHOTO_GAME;
                break;
            }
            break;

        case SUPERVISOR_STATE_ERROR:
        failure:
            this->ReleaseGameManagers();
            this->LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
            this->criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]--;
            return CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS;
        }

        this->activeSceneState = this->requestedSceneState;
        this->LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);
        this->criticalSectionLockCounts[SUPERVISOR_LOCK_FRAME_AND_SCENE]--;
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}
