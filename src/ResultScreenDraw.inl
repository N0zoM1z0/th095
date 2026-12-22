static __forceinline void DrawResultTotalScorePhase(Float3 *position)
{
    i32 totalScore = 0;
    for (u32 scoreIndex = 0; scoreIndex < RESULT_SAVE_SLOT_COUNT; scoreIndex++)
    {
        totalScore += g_ResultSaveData->scoreEntries[scoreIndex].score;
    }
    position->x = 230.0f;
    position->y = 68.0f;
    position->z = 0.0f;
    g_AsciiManager.AddFormatText(position, "Total Score %.8d", totalScore);
}

static __forceinline void DrawResultBestShotLinePhase(
    ResultScreen *resultScreen, Float3 *position)
{
    i32 photoIndex = resultScreen->photoCursor.GetCurrent();
    position->x = 230.0f;
    position->y = 290.0f;
    position->z = 0.0f;
    g_AsciiManager.AddFormatText(
        position, "  Best Shot   %.6d",
        g_PhotoStage->slots[photoIndex].score);
}

static __forceinline void DrawResultShotLinePhase(
    ResultScreen *resultScreen, Float3 *position)
{
    i32 photoIndex = resultScreen->photoCursor.GetCurrent();
    position->x = 230.0f;
    position->y = 290.0f;
    position->z = 0.0f;
    g_AsciiManager.AddFormatText(
        position, "       Shot   %.6d",
        g_PhotoStage->slots[photoIndex].score);
}

ChainCallbackResult ResultScreen::Draw()
{
    Float3 nameEntryTitlePosition;
    Float3 replayTitlePosition;
    Float3 messagePosition;
    Float3 slowRatePosition;
    Float3 totalScoreTextPosition;
    Float3 highPointsPosition;
    Float3 currentScorePosition;
    Float3 shotPosition;
    Float3 bestPhotoPosition;
    f32 columnX;
    f32 lineY;
    f32 textDepth;
    i32 keyboardCol;
    char key[16];
    f32 keyOffsetX;
    f32 keyOffsetY;
    Float3 keyCapPosition;
    tm *replayNameTimestamp;
    Float3 namePosition;
    char entryLevelText[8];
    char nameScene[8];
    i32 chosenReplay;
    tm *slotTime;
    i32 replayIdx;
    Float3 replayListPosition;
    char listLevel[8];
    char replayListStageText[8];
    i32 scoreIndex;

    for (scoreIndex = 0; scoreIndex < RESULT_VM_COUNT; scoreIndex++)
    {
        this->vms[scoreIndex].Draw();
    }
    this->photoVm.Draw();
    this->photoTransitionVm.Draw();

    switch (this->state)
    {
    case RESULT_SCREEN_REPLAY_RESULT_MENU:
        this->auxiliaryVms[0].Draw();
        this->auxiliaryVms[1].Draw();
        break;

    case RESULT_SCREEN_PHOTO_RESULT_MENU:
    {
        if (this->stateTimer.GetCurrent() < 30)
        {
            g_AsciiManager.color.color =
                (((this->stateTimer.GetCurrent() * 255) / 32) << 24) |
                0x00ffffff;
        }

        if (this->photoCursor.GetCurrent() == g_PhotoStage->FindBestShot())
        {
            DrawResultBestShotLinePhase(this, &bestPhotoPosition);
        }
        else
        {
            DrawResultShotLinePhase(this, &shotPosition);
        }

        currentScorePosition.x = 230.0f;
        currentScorePosition.y = 40.0f;
        currentScorePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &currentScorePosition, "      Score  %.7d",
            g_ActivePhotoGameTask->score);

        highPointsPosition.x = 230.0f;
        highPointsPosition.y = 54.0f;
        highPointsPosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &highPointsPosition, " High Score  %.7d",
            g_ResultSaveData
                ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex]
                .score);

        DrawResultTotalScorePhase(&totalScoreTextPosition);

        if (this->stateTimer.GetCurrent() < 30)
        {
            g_AsciiManager.color.color =
                (((this->stateTimer.GetCurrent() * 255) / 32) << 24) |
                0x00d0d0e0;
        }
        else
        {
            g_AsciiManager.color.color = 0xffd0d0e0;
        }
        slowRatePosition.x = 230.0f;
        slowRatePosition.y = 82.0f;
        slowRatePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &slowRatePosition, "  Slow Rate      %2.0f%%",
            g_ResultSaveData
                ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex]
                .highScoreSlowRate);
        g_AsciiManager.color.color = 0xffffffff;

        if (this->notificationTimer > 0)
        {
            g_AsciiManager.color.color = 0xffffff00;
            messagePosition.x = 212.0f;
            messagePosition.y = 224.0f;
            messagePosition.z = 0.0f;
            g_AsciiManager.AddFormatText(
                &messagePosition, "BestShot was overwrited!");
            g_AsciiManager.color.color = 0xffffffff;
            this->notificationTimer--;
        }
        break;
    }

    case RESULT_SCREEN_REPLAY_SLOT_SELECT:
    {
        replayTitlePosition.x = 160.0f;
        replayTitlePosition.y = 32.0f;
        replayTitlePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &replayTitlePosition, "Select Replay Number");

        replayListPosition.x = 144.0f;
        replayListPosition.y = 64.0f;
        replayListPosition.z = 0.0f;
        for (replayIdx = 0; replayIdx < REPLAY_NUMBERED_SLOT_COUNT; replayIdx++)
        {
            if (this->replayCursor.GetCurrent() == replayIdx)
            {
                g_AsciiManager.color.color = 0xffffffff;
            }
            else
            {
                g_AsciiManager.color.color = 0xff404040;
            }

            if (this->replays[replayIdx] == NULL ||
                this->replays[replayIdx]->activeInputData == NULL)
            {
                g_AsciiManager.AddFormatText(
                    &replayListPosition, "No.%.2d %s %s-%s %s ------",
                    replayIdx + 1, "--------", "--", "-", "--/-- --:--");
            }
            else
            {
                slotTime = LocalTimeFromStoredTimestamp(
                    &this->replays[replayIdx]
                        ->activeInputData->timestamp);

                if (this->replays[replayIdx]->activeInputData->sceneGroup == SCENE_EXTRA_GROUP)
                {
                    strcpy(listLevel, "EX");
                }
                else
                {
                    sprintf(listLevel, "%2d",
                            this->replays[replayIdx]
                                    ->activeInputData->sceneGroup +
                                1);
                }
                sprintf(replayListStageText, "%d",
                        this->replays[replayIdx]->activeInputData->sceneIndex + 1);
                g_AsciiManager.AddFormatText(
                    &replayListPosition,
                    "No.%.2d %s %s-%s %.2d/%.2d %.2d:%.2d %6d",
                    replayIdx + 1,
                    this->replays[replayIdx]->activeInputData->replayName,
                    listLevel, replayListStageText,
                    slotTime->tm_mon + 1,
                    slotTime->tm_mday, slotTime->tm_hour,
                    slotTime->tm_min,
                    this->replays[replayIdx]->activeInputData->score);
            }
            replayListPosition.y += 18.0f;
        }
        g_AsciiManager.color.color = 0xffffffff;
        break;
    }

    case RESULT_SCREEN_REPLAY_NAME_ENTRY:
    {
        nameEntryTitlePosition.x = 160.0f;
        nameEntryTitlePosition.y = 32.0f;
        nameEntryTitlePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &nameEntryTitlePosition, "Replay Name Regist");

        namePosition.x = 144.0f;
        namePosition.y = 128.0f;
        namePosition.z = 0.0f;
        g_AsciiManager.color.color = 0xa0ffffc0;
        namePosition.x =
            (f32)(this->replayNameCursor * 9) + 198.0f;
        g_AsciiManager.AddFormatText(&namePosition, "_");

        namePosition.x = 144.0f;
        g_AsciiManager.color.color = 0xffffffff;
        chosenReplay = this->replayCursor.current;
        replayNameTimestamp = LocalTimeFromStoredTimestamp(
            &g_ReplayManager->activeInputData->timestamp);
        if (g_SelectedScene->group == SCENE_EXTRA_GROUP)
        {
            strcpy(entryLevelText, "EX");
        }
        else
        {
            sprintf(entryLevelText, " %d",
                    g_SelectedScene->group + 1);
        }
        sprintf(nameScene, "%d", g_SelectedScene->scene + 1);
        g_AsciiManager.AddFormatText(
            &namePosition,
            "No.%.2d %s %s-%s %.2d/%.2d %.2d:%.2d %6d",
            chosenReplay + 1, this->replayName, entryLevelText,
            nameScene, replayNameTimestamp->tm_mon + 1,
            replayNameTimestamp->tm_mday, replayNameTimestamp->tm_hour,
            replayNameTimestamp->tm_min,
            g_ActivePhotoGameTask->score);

        lineY = 320.0f;
        textDepth = 0.0f;
        for (scoreIndex = 0; scoreIndex < 6; scoreIndex++)
        {
            columnX = 208.0f;
            for (keyboardCol = 0; keyboardCol < 16; keyboardCol++)
            {
                columnX += 12.0f;
                keyOffsetY = 0.0f;
                keyOffsetX = 0.0f;
                if (this->keyboardSelection == scoreIndex * 16 + keyboardCol)
                {
                    g_AsciiManager.color.color = 0xffffffc0;
                    if (this->stateTimer.current % 32 < 16)
                    {
                        keyOffsetY = (this->stateTimer.current % 16) *
                                      0.8f / 16.0f +
                                  1.2f;
                    }
                    else
                    {
                        keyOffsetY = 2.0f -
                                  (this->stateTimer.current % 16) *
                                      0.8f / 16.0f;
                    }
                    g_AsciiManager.scaleX = keyOffsetY;
                    g_AsciiManager.scaleY = keyOffsetY;
                    keyOffsetY = -(keyOffsetY - 1.0f) * 8.0f;
                    keyOffsetX = keyOffsetY;
                }
                else
                {
                    g_AsciiManager.color.color = 0xc0c0c0c0;
                    g_AsciiManager.scaleX = 1.0f;
                    g_AsciiManager.scaleY = 1.0f;
                }

                keyCapPosition.x = columnX + keyOffsetY;
                keyCapPosition.y = lineY + keyOffsetX;
                keyCapPosition.z = textDepth;

                key[0] =
                    g_ResultAlphabet[scoreIndex * 16 + keyboardCol];
                key[1] = '\0';
                if (scoreIndex == 5)
                {
                    if (keyboardCol == 14)
                    {
                        key[0] = 0x7f;
                    }
                    else if (keyboardCol == 15)
                    {
                        key[0] = (char)0x80;
                    }
                    else if (keyboardCol == 13)
                    {
                        key[0] = (char)0x81;
                    }
                }
                g_AsciiManager.AddString(
                    &keyCapPosition, key);
            }
            lineY += 16.0f;
        }
        g_AsciiManager.scaleX = 1.0f;
        g_AsciiManager.scaleY = 1.0f;
        break;
    }
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}
