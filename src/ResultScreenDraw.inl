// Result screen text layout, in 640x480 screen coordinates.
#define RESULT_STATS_X 230.0f
#define RESULT_SCORE_Y 40.0f
#define RESULT_HIGH_SCORE_Y 54.0f
#define RESULT_TOTAL_SCORE_Y 68.0f
#define RESULT_SLOW_RATE_Y 82.0f
#define RESULT_SHOT_SCORE_Y 290.0f
#define RESULT_MESSAGE_X 212.0f
#define RESULT_MESSAGE_Y 224.0f
#define RESULT_TITLE_X 160.0f
#define RESULT_TITLE_Y 32.0f
#define RESULT_LIST_X 144.0f
#define RESULT_LIST_Y 64.0f
#define RESULT_LIST_LINE_HEIGHT 18.0f
#define RESULT_NAME_ROW_Y 128.0f
#define RESULT_NAME_CURSOR_X 198.0f
#define RESULT_NAME_CHAR_WIDTH 9
#define RESULT_KEYBOARD_X 208.0f
#define RESULT_KEYBOARD_Y 320.0f
#define RESULT_KEY_SPACING_X 12.0f
#define RESULT_KEY_SPACING_Y 16.0f
// The selected key pulses between these scales and is shifted to stay centred.
#define RESULT_KEY_PULSE_MIN_SCALE 1.2f
#define RESULT_KEY_PULSE_MAX_SCALE 2.0f
#define RESULT_KEY_PULSE_RANGE 0.8f
#define RESULT_KEY_PULSE_HALF_FRAMES 16
#define RESULT_KEY_PULSE_HALF_FRAMES_F 16.0f
#define RESULT_KEY_CENTRING 8.0f

enum
{
    RESULT_STATS_FADE_FRAMES = 30,
    RESULT_STATS_FADE_DIVISOR = 32,
    RESULT_SLOW_RATE_COLOR = 0xffd0d0e0,
    RESULT_NOTICE_COLOR = 0xffffff00,
    RESULT_UNSELECTED_SLOT_COLOR = 0xff404040,
    RESULT_NAME_CURSOR_COLOR = 0xa0ffffc0,
    RESULT_SELECTED_KEY_COLOR = 0xffffffc0,
    RESULT_KEY_COLOR = 0xc0c0c0c0,
};

static __forceinline void DrawResultTotalScore(Float3 *position)
{
    i32 totalScore = 0;
    for (u32 scoreIndex = 0; scoreIndex < RESULT_SAVE_SLOT_COUNT; scoreIndex++)
    {
        totalScore += g_ResultSaveData->scoreEntries[scoreIndex].score;
    }
    position->x = RESULT_STATS_X;
    position->y = RESULT_TOTAL_SCORE_Y;
    position->z = 0.0f;
    g_AsciiManager.AddFormatText(position, "Total Score %.8d", totalScore);
}

static __forceinline void DrawResultBestShotLine(
    ResultScreen *resultScreen, Float3 *position)
{
    i32 photoIndex = resultScreen->photoCursor.GetCurrent();
    position->x = RESULT_STATS_X;
    position->y = RESULT_SHOT_SCORE_Y;
    position->z = 0.0f;
    g_AsciiManager.AddFormatText(
        position, "  Best Shot   %.6d",
        g_PhotoStage->slots[photoIndex].score);
}

static __forceinline void DrawResultShotLine(
    ResultScreen *resultScreen, Float3 *position)
{
    i32 photoIndex = resultScreen->photoCursor.GetCurrent();
    position->x = RESULT_STATS_X;
    position->y = RESULT_SHOT_SCORE_Y;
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
        if (this->stateTimer.GetCurrent() < RESULT_STATS_FADE_FRAMES)
        {
            g_AsciiManager.color.color =
                (((this->stateTimer.GetCurrent() * 255) / RESULT_STATS_FADE_DIVISOR) << 24) |
                COLOR_RGB_MASK;
        }

        if (this->photoCursor.GetCurrent() == g_PhotoStage->FindBestShot())
        {
            DrawResultBestShotLine(this, &bestPhotoPosition);
        }
        else
        {
            DrawResultShotLine(this, &shotPosition);
        }

        currentScorePosition.x = RESULT_STATS_X;
        currentScorePosition.y = RESULT_SCORE_Y;
        currentScorePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &currentScorePosition, "      Score  %.7d",
            g_ActivePhotoGameTask->score);

        highPointsPosition.x = RESULT_STATS_X;
        highPointsPosition.y = RESULT_HIGH_SCORE_Y;
        highPointsPosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &highPointsPosition, " High Score  %.7d",
            g_ResultSaveData
                ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex]
                .score);

        DrawResultTotalScore(&totalScoreTextPosition);

        if (this->stateTimer.GetCurrent() < RESULT_STATS_FADE_FRAMES)
        {
            g_AsciiManager.color.color =
                (((this->stateTimer.GetCurrent() * 255) / RESULT_STATS_FADE_DIVISOR) << 24) |
                COLOR_RGB(RESULT_SLOW_RATE_COLOR);
        }
        else
        {
            g_AsciiManager.color.color = RESULT_SLOW_RATE_COLOR;
        }
        slowRatePosition.x = RESULT_STATS_X;
        slowRatePosition.y = RESULT_SLOW_RATE_Y;
        slowRatePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &slowRatePosition, "  Slow Rate      %2.0f%%",
            g_ResultSaveData
                ->scoreEntries[g_ActivePhotoGameTask->bestShotIndex]
                .highScoreSlowRate);
        g_AsciiManager.color.color = COLOR_WHITE;

        if (this->notificationTimer > 0)
        {
            g_AsciiManager.color.color = RESULT_NOTICE_COLOR;
            messagePosition.x = RESULT_MESSAGE_X;
            messagePosition.y = RESULT_MESSAGE_Y;
            messagePosition.z = 0.0f;
            g_AsciiManager.AddFormatText(
                &messagePosition, "BestShot was overwrited!");
            g_AsciiManager.color.color = COLOR_WHITE;
            this->notificationTimer--;
        }
        break;
    }

    case RESULT_SCREEN_REPLAY_SLOT_SELECT:
    {
        replayTitlePosition.x = RESULT_TITLE_X;
        replayTitlePosition.y = RESULT_TITLE_Y;
        replayTitlePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &replayTitlePosition, "Select Replay Number");

        replayListPosition.x = RESULT_LIST_X;
        replayListPosition.y = RESULT_LIST_Y;
        replayListPosition.z = 0.0f;
        for (replayIdx = 0; replayIdx < REPLAY_NUMBERED_SLOT_COUNT; replayIdx++)
        {
            if (this->replayCursor.GetCurrent() == replayIdx)
            {
                g_AsciiManager.color.color = COLOR_WHITE;
            }
            else
            {
                g_AsciiManager.color.color = RESULT_UNSELECTED_SLOT_COLOR;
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
            replayListPosition.y += RESULT_LIST_LINE_HEIGHT;
        }
        g_AsciiManager.color.color = COLOR_WHITE;
        break;
    }

    case RESULT_SCREEN_REPLAY_NAME_ENTRY:
    {
        nameEntryTitlePosition.x = RESULT_TITLE_X;
        nameEntryTitlePosition.y = RESULT_TITLE_Y;
        nameEntryTitlePosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &nameEntryTitlePosition, "Replay Name Regist");

        namePosition.x = RESULT_LIST_X;
        namePosition.y = RESULT_NAME_ROW_Y;
        namePosition.z = 0.0f;
        g_AsciiManager.color.color = RESULT_NAME_CURSOR_COLOR;
        namePosition.x =
            (f32)(this->replayNameCursor * RESULT_NAME_CHAR_WIDTH) +
            RESULT_NAME_CURSOR_X;
        g_AsciiManager.AddFormatText(&namePosition, "_");

        namePosition.x = RESULT_LIST_X;
        g_AsciiManager.color.color = COLOR_WHITE;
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

        lineY = RESULT_KEYBOARD_Y;
        textDepth = 0.0f;
        for (scoreIndex = 0; scoreIndex < RESULT_KEYBOARD_ROWS; scoreIndex++)
        {
            columnX = RESULT_KEYBOARD_X;
            for (keyboardCol = 0; keyboardCol < RESULT_KEYBOARD_COLUMNS; keyboardCol++)
            {
                columnX += RESULT_KEY_SPACING_X;
                keyOffsetY = 0.0f;
                keyOffsetX = 0.0f;
                if (this->keyboardSelection ==
                    scoreIndex * RESULT_KEYBOARD_COLUMNS + keyboardCol)
                {
                    g_AsciiManager.color.color = RESULT_SELECTED_KEY_COLOR;
                    if (this->stateTimer.current %
                            (RESULT_KEY_PULSE_HALF_FRAMES * 2) <
                        RESULT_KEY_PULSE_HALF_FRAMES)
                    {
                        keyOffsetY = (this->stateTimer.current %
                                      RESULT_KEY_PULSE_HALF_FRAMES) *
                                         RESULT_KEY_PULSE_RANGE /
                                         RESULT_KEY_PULSE_HALF_FRAMES_F +
                                     RESULT_KEY_PULSE_MIN_SCALE;
                    }
                    else
                    {
                        keyOffsetY = RESULT_KEY_PULSE_MAX_SCALE -
                                     (this->stateTimer.current %
                                      RESULT_KEY_PULSE_HALF_FRAMES) *
                                         RESULT_KEY_PULSE_RANGE /
                                         RESULT_KEY_PULSE_HALF_FRAMES_F;
                    }
                    g_AsciiManager.scaleX = keyOffsetY;
                    g_AsciiManager.scaleY = keyOffsetY;
                    keyOffsetY = -(keyOffsetY - 1.0f) * RESULT_KEY_CENTRING;
                    keyOffsetX = keyOffsetY;
                }
                else
                {
                    g_AsciiManager.color.color = RESULT_KEY_COLOR;
                    g_AsciiManager.scaleX = 1.0f;
                    g_AsciiManager.scaleY = 1.0f;
                }

                keyCapPosition.x = columnX + keyOffsetY;
                keyCapPosition.y = lineY + keyOffsetX;
                keyCapPosition.z = textDepth;

                key[0] =
                    g_ResultAlphabet
                        [scoreIndex * RESULT_KEYBOARD_COLUMNS + keyboardCol];
                key[1] = '\0';
                if (scoreIndex == RESULT_KEYBOARD_ROWS - 1)
                {
                    if (keyboardCol ==
                        RESULT_KEY_BACKSPACE % RESULT_KEYBOARD_COLUMNS)
                    {
                        key[0] = RESULT_GLYPH_BACKSPACE;
                    }
                    else if (keyboardCol ==
                             RESULT_KEY_END % RESULT_KEYBOARD_COLUMNS)
                    {
                        key[0] = (char)RESULT_GLYPH_END;
                    }
                    else if (keyboardCol ==
                             RESULT_KEY_SPACE % RESULT_KEYBOARD_COLUMNS)
                    {
                        key[0] = (char)RESULT_GLYPH_SPACE;
                    }
                }
                g_AsciiManager.AddString(
                    &keyCapPosition, key);
            }
            lineY += RESULT_KEY_SPACING_Y;
        }
        g_AsciiManager.scaleX = 1.0f;
        g_AsciiManager.scaleY = 1.0f;
        break;
    }
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}
