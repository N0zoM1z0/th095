#include "AnmManager.hpp"
#include "FrontEndController.hpp"
#include "FrontEndLocalTime.hpp"
#include "SceneSelect.hpp"
#include "SceneSelectAnm.hpp"

namespace th095
{

static __forceinline AnmVm *FindDetailVm(FrontEndController *menu, i32 index)
{
    return g_AnmManager->GetVm(menu->vmIds.values[index]);
}

inline void FrontEndController::SetDetailDigitSpriteInline(
    i32 vmIndex, i32 spriteIndex)
{
    this->sceneAnm->SetSprite(FindDetailVm(this, vmIndex), spriteIndex);
}

inline void FrontEndController::ShowDetailDigitInline(i32 vmIndex)
{
    FindDetailVm(this, vmIndex)->drawEnabled = 1;
}

inline void FrontEndController::HideDetailDigitInline(i32 vmIndex)
{
    FindDetailVm(this, vmIndex)->drawEnabled = 0;
}


#define SET_DETAIL_SPRITE(vmIndex, spriteIndex)                               \
    this->SetDetailDigitSpriteInline(vmIndex, spriteIndex)

void FrontEndController::UpdateSelectedSceneDetails()
{
    i32 value;
    tm *captureTime;

    if (g_ResultSaveData->scoreEntries[this->selectedScoreEntryIndex]
            .captureTime == 0)
    {
        SET_DETAIL_SPRITE(SCENE_DETAIL_MONTH_TENS, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_MONTH_ONES, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_DAY_TENS, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_DAY_ONES, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_HOUR_TENS, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_HOUR_ONES, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_MINUTE_TENS, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_MINUTE_ONES, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_100000, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_10000, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_1000, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_100, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_10, SCENE_DETAIL_ORANGE_DASH);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_1, SCENE_DETAIL_ORANGE_DASH);
    }
    else
    {
        captureTime = LocalTimeFromStoredTimestamp(
            &g_ResultSaveData->scoreEntries[this->selectedScoreEntryIndex]
                 .captureTime);

        SET_DETAIL_SPRITE(SCENE_DETAIL_MONTH_TENS, (captureTime->tm_mon + 1) / 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_MONTH_ONES, (captureTime->tm_mon + 1) % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_DAY_TENS, captureTime->tm_mday / 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_DAY_ONES, captureTime->tm_mday % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_HOUR_TENS, captureTime->tm_hour / 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_HOUR_ONES, captureTime->tm_hour % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_MINUTE_TENS, captureTime->tm_min / 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_MINUTE_ONES, captureTime->tm_min % 10 + SCENE_DETAIL_ORANGE_ZERO);

        value = g_ResultSaveData
                    ->scoreEntries[this->selectedScoreEntryIndex]
                    .scoreBreakdown.finalScore;
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_100000, value / 100000 % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_10000, value / 10000 % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_1000, value / 1000 % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_100, value / 100 % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_10, value / 10 % 10 + SCENE_DETAIL_ORANGE_ZERO);
        SET_DETAIL_SPRITE(SCENE_DETAIL_SCORE_1, value % 10 + SCENE_DETAIL_ORANGE_ZERO);
    }

    value = g_ResultSaveData->scoreEntries[this->selectedScoreEntryIndex]
                .attemptCount;
    if (value / 100000 != 0)
    {
        SET_DETAIL_SPRITE(SCENE_DETAIL_ATTEMPTS_100000, value / 100000 % 10 + SCENE_DETAIL_GREEN_ZERO);
        this->ShowDetailDigitInline(SCENE_DETAIL_ATTEMPTS_100000);
    }
    else
    {
        this->HideDetailDigitInline(SCENE_DETAIL_ATTEMPTS_100000);
    }

    if (value / 10000 != 0)
    {
        SET_DETAIL_SPRITE(SCENE_DETAIL_ATTEMPTS_10000, value / 10000 % 10 + SCENE_DETAIL_GREEN_ZERO);
        this->ShowDetailDigitInline(SCENE_DETAIL_ATTEMPTS_10000);
    }
    else
    {
        this->HideDetailDigitInline(SCENE_DETAIL_ATTEMPTS_10000);
    }

    if (value / 1000 != 0)
    {
        SET_DETAIL_SPRITE(SCENE_DETAIL_ATTEMPTS_1000, value / 1000 % 10 + SCENE_DETAIL_GREEN_ZERO);
        this->ShowDetailDigit(SCENE_DETAIL_ATTEMPTS_1000);
    }
    else
    {
        this->HideDetailDigit(SCENE_DETAIL_ATTEMPTS_1000);
    }

    if (value / 100 != 0)
    {
        this->SetDetailDigitSprite(SCENE_DETAIL_ATTEMPTS_100, value / 100 % 10 + SCENE_DETAIL_GREEN_ZERO);
        this->ShowDetailDigit(SCENE_DETAIL_ATTEMPTS_100);
    }
    else
    {
        this->HideDetailDigit(SCENE_DETAIL_ATTEMPTS_100);
    }

    if (value / 10 != 0)
    {
        this->SetDetailDigitSprite(SCENE_DETAIL_ATTEMPTS_10, value / 10 % 10 + SCENE_DETAIL_GREEN_ZERO);
        this->ShowDetailDigit(SCENE_DETAIL_ATTEMPTS_10);
    }
    else
    {
        this->HideDetailDigit(SCENE_DETAIL_ATTEMPTS_10);
    }

    this->SetDetailDigitSprite(SCENE_DETAIL_ATTEMPTS_1, value % 10 + SCENE_DETAIL_GREEN_ZERO);
}

#undef SET_DETAIL_SPRITE
#undef LocalTimeFromStoredTimestamp

void FrontEndController::SetDetailDigitSprite(i32 vmIndex, i32 spriteIndex)
{
    this->SetDetailDigitSpriteInline(vmIndex, spriteIndex);
}

void FrontEndController::ShowDetailDigit(i32 vmIndex)
{
    this->ShowDetailDigitInline(vmIndex);
}

void FrontEndController::HideDetailDigit(i32 vmIndex)
{
    this->HideDetailDigitInline(vmIndex);
}

} // namespace th095
