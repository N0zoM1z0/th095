#include "FrontEndController.hpp"
#include "SupervisorLockSlot.hpp"

namespace th095
{

ChainCallbackResult __fastcall FrontEndController::OnUpdate(void *argument)
{
    return static_cast<FrontEndController *>(argument)->Update();
}

} // namespace th095

#include "AsciiManager.hpp"
#include "FrontEndLocalTime.hpp"
#include "Main.hpp"
#include "ReplayManager.hpp"
#include "ScoreData.hpp"
#include "ZunColor.hpp"
#include "ZunMath.hpp"

#include <stdio.h>
#include <string.h>
#include <time.h>

// Scene-select summary and replay-browser text layout, in screen coordinates.
#define SUMMARY_TOTAL_SCORE_X 516.0f
#define SUMMARY_TOTAL_SCORE_Y 34.0f
#define SUMMARY_SUCCESS_COUNT_X 468.0f
#define SUMMARY_SUCCESS_COUNT_Y 48.0f
#define SUMMARY_SCENE_RECORD_X 242.0f
#define SUMMARY_HIGH_SCORE_Y 332.0f
#define SUMMARY_SLOW_RATE_Y 346.0f
#define SUMMARY_SHOT_SLOW_RATE_X 382.0f
#define SUMMARY_SHOT_SLOW_RATE_Y 285.0f
#define SUMMARY_LOCK_MARK_X 435.0f
#define SUMMARY_LOCK_MARK_Y 124.0f
#define SUMMARY_SMALL_TEXT_SCALE 0.75f
#define REPLAY_LIST_X 104.0f
#define REPLAY_LIST_Y 88.0f
#define REPLAY_LIST_LINE_HEIGHT 18.0f

enum
{
    SUMMARY_SLOW_RATE_COLOR = 0xff80d0d0,
    SUMMARY_SHOT_NOTE_COLOR = 0xffc0e0e0,
    REPLAY_LIST_UNSELECTED_COLOR = 0xff404040,
    // User replay files are named th95_udXXXX.rpy; the list shows XXXX.
    REPLAY_USER_ID_OFFSET = 7,
};

namespace th095
{

// The target materializes each replay page/selection read through a distinct
// value home. Keeping the real member read inside this bounded inline helper
// preserves those four VC7.1 temporaries without introducing inert storage.
static __forceinline i32 FrontEndDrawSnapshot(i32 value)
{
    return value;
}

static __forceinline void FrontEndDrawSceneSummary(
    FrontEndController *view)
{
    Float3 totalPosition;
    Float3 slowTextPosition;
    Float3 highScoreTextPosition;
    Float3 photoCountPosition;
    Float3 photoSlowPosition;
    u32 sceneIndex;
    i32 totalScore;
    Float3 markerPosition;
        totalScore = 0;
        for (sceneIndex = 0; sceneIndex < RESULT_SAVE_SLOT_COUNT; sceneIndex++)
        {
            totalScore += g_ResultSaveData->scoreEntries[sceneIndex].score;
        }

        totalPosition.x = SUMMARY_TOTAL_SCORE_X;
        totalPosition.y = SUMMARY_TOTAL_SCORE_Y;
        totalPosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &totalPosition, "%.8d\n", totalScore);

        photoCountPosition.x = SUMMARY_SUCCESS_COUNT_X;
        photoCountPosition.y = SUMMARY_SUCCESS_COUNT_Y;
        photoCountPosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &photoCountPosition, "%2d Scene Success\n",
            g_ResultSaveData->CountCapturedScenes());

        highScoreTextPosition.x = SUMMARY_SCENE_RECORD_X;
        highScoreTextPosition.y = SUMMARY_HIGH_SCORE_Y;
        highScoreTextPosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &highScoreTextPosition, "High Score %.6d", g_ResultSaveData->scoreEntries[view->selectedScoreEntryIndex].score);

        g_AsciiManager.color.color = SUMMARY_SLOW_RATE_COLOR;
        slowTextPosition.x = SUMMARY_SCENE_RECORD_X;
        slowTextPosition.y = SUMMARY_SLOW_RATE_Y;
        slowTextPosition.z = 0.0f;
        g_AsciiManager.AddFormatText(
            &slowTextPosition, "Slow Rate  %2.0f%%", g_ResultSaveData->scoreEntries[view->selectedScoreEntryIndex].highScoreSlowRate);
        g_AsciiManager.color.color = COLOR_WHITE;

        if (view->flagBits.showRates)
        {
            g_AsciiManager.color.color = SUMMARY_SHOT_NOTE_COLOR;
            g_AsciiManager.scaleX = SUMMARY_SMALL_TEXT_SCALE;
            g_AsciiManager.scaleY = SUMMARY_SMALL_TEXT_SCALE;
            photoSlowPosition.x = SUMMARY_SHOT_SLOW_RATE_X;
            photoSlowPosition.y = SUMMARY_SHOT_SLOW_RATE_Y;
            photoSlowPosition.z = 0.0f;
            g_AsciiManager.AddFormatText(
                &photoSlowPosition, "%2.0f%%", g_ResultSaveData->scoreEntries[view->selectedScoreEntryIndex].bestShotSlowRate);
            g_AsciiManager.scaleX = 1.0f;
            g_AsciiManager.scaleY = 1.0f;
            g_AsciiManager.color.color = COLOR_WHITE;
        }

        if (g_ResultSaveData->scoreEntries[view->selectedScoreEntryIndex].flagBits.bestShotLocked)
        {
            g_AsciiManager.color.color = SUMMARY_SHOT_NOTE_COLOR;
            g_AsciiManager.scaleX = SUMMARY_SMALL_TEXT_SCALE;
            g_AsciiManager.scaleY = SUMMARY_SMALL_TEXT_SCALE;
            markerPosition.x = SUMMARY_LOCK_MARK_X;
            markerPosition.y = SUMMARY_LOCK_MARK_Y;
            markerPosition.z = 0.0f;
            g_AsciiManager.AddFormatText(
                &markerPosition, "L", g_ResultSaveData->scoreEntries[view->selectedScoreEntryIndex].bestShotSlowRate);
            g_AsciiManager.scaleX = 1.0f;
            g_AsciiManager.scaleY = 1.0f;
            g_AsciiManager.color.color = COLOR_WHITE;
        }

}


// The replay browser reuses its user-id, scene and level buffers across rows.
ChainCallbackResult FrontEndController::Draw()
{
    switch (this->requestedState)
    {
    case FRONT_END_REQUESTED_STATE_SCENE_SELECT:
        FrontEndDrawSceneSummary(this);
        break;
    case FRONT_END_REQUESTED_STATE_REPLAY_BROWSER:
    {
        char userId[5];
        char sceneLabel[8];
        char levelText[8];
        Float3 linePosition(REPLAY_LIST_X, REPLAY_LIST_Y, 0.0f);

        g_Supervisor.EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]++;
        for (i32 replayIndex = FrontEndDrawSnapshot(this->groupCursor.current) * REPLAY_BROWSER_ROWS_PER_PAGE;
             replayIndex < FrontEndDrawSnapshot(this->groupCursor.current) * REPLAY_BROWSER_ROWS_PER_PAGE + REPLAY_BROWSER_ROWS_PER_PAGE;
             replayIndex++)
        {
            if (FrontEndDrawSnapshot(this->secondaryCursor.current) == replayIndex % REPLAY_BROWSER_ROWS_PER_PAGE)
            {
                g_AsciiManager.color.color = COLOR_WHITE;
            }
            else
            {
                g_AsciiManager.color.color = REPLAY_LIST_UNSELECTED_COLOR;
            }

            if (FrontEndDrawSnapshot(this->groupCursor.current) == REPLAY_BROWSER_NUMBERED_PAGE)
            {
                if (this->replays[replayIndex] == NULL || this->replays[replayIndex]->activeInputData == NULL)
                {
                    g_AsciiManager.AddFormatText(
                        &linePosition,
                        "No.%.2d --------  *-* --/--/-- --:-- ------ --%%",
                        replayIndex + 1);
                }
                else
                {
                    tm *timestamp = LocalTimeFromStoredTimestamp(
                        &this->replays[replayIndex]->activeInputData->timestamp);


                    if (this->replays[replayIndex]->activeInputData->sceneGroup == SCENE_EXTRA_GROUP)
                    {
                        strcpy(levelText, "EX");
                    }
                    else
                    {
                        sprintf(levelText, "%2d", this->replays[replayIndex]->activeInputData->sceneGroup + 1);
                    }
                    sprintf(sceneLabel, "%d", this->replays[replayIndex]->activeInputData->sceneIndex + 1);
                    g_AsciiManager.AddFormatText(
                        &linePosition,
                        "No.%.2d %s %s-%s %.2d/%.2d/%.2d %.2d:%.2d %6d %2.0f%%",
                        replayIndex + 1, this->replays[replayIndex]->activeInputData->replayName, levelText,
                        sceneLabel, timestamp->tm_year % 100,
                        timestamp->tm_mon + 1, timestamp->tm_mday,
                        timestamp->tm_hour, timestamp->tm_min, this->replays[replayIndex]->activeInputData->score,
                        this->replays[replayIndex]->activeInputData->slowRate);
                }
            }
            else if (this->replays[replayIndex] == NULL || this->replays[replayIndex]->activeInputData == NULL)
            {
                    g_AsciiManager.AddFormatText(
                    &linePosition,
                    "User---- --------  *-* --/--/-- --:-- ------ --.-%%");
            }
            else
            {
                tm *timestamp = LocalTimeFromStoredTimestamp(
                    &this->replays[replayIndex]->activeInputData->timestamp);


                if (this->replays[replayIndex]->activeInputData->sceneGroup == SCENE_EXTRA_GROUP)
                {
                    strcpy(levelText, "EX");
                }
                else
                {
                    sprintf(levelText, "%2d", this->replays[replayIndex]->activeInputData->sceneGroup + 1);
                }
                sprintf(sceneLabel, "%d", this->replays[replayIndex]->activeInputData->sceneIndex + 1);
                memcpy(userId, this->replays[replayIndex]->path + REPLAY_USER_ID_OFFSET, sizeof(userId) - 1);
                userId[sizeof(userId) - 1] = '\0';
                g_AsciiManager.AddFormatText(
                    &linePosition,
                    "User%.4s %s %s-%s %.2d/%.2d/%.2d %.2d:%.2d %6d %2.0f%%",
                    userId, this->replays[replayIndex]->activeInputData->replayName, levelText, sceneLabel,
                    timestamp->tm_year % 100, timestamp->tm_mon + 1,
                    timestamp->tm_mday, timestamp->tm_hour,
                    timestamp->tm_min, this->replays[replayIndex]->activeInputData->score, this->replays[replayIndex]->activeInputData->slowRate);
            }
            linePosition.y += REPLAY_LIST_LINE_HEIGHT;
        }
        g_Supervisor.LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRONT_END_DATA);
        g_Supervisor.criticalSectionLockCounts[SUPERVISOR_LOCK_FRONT_END_DATA]--;
        g_AsciiManager.color.color = COLOR_WHITE;
    }
        break;
    }

    return CHAIN_CALLBACK_RESULT_CONTINUE;
}


ChainCallbackResult __fastcall FrontEndController::OnDraw(void *controller)
{
    return static_cast<FrontEndController *>(controller)->Draw();
}

#undef LocalTimeFromStoredTimestamp

} // namespace th095
