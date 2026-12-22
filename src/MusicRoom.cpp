#include "AnmManager.hpp"
#include "AnmDrawLayer.hpp"
#include "FileOpenSource.hpp"
#include "ControllerInputSlot.hpp"
#include "Global.hpp"
#include "FrontEndController.hpp"
#include "TitleVersionAnm.hpp"
#include "TitleSharedAnm.hpp"
#include "TextAnmScript.hpp"
#include "SceneSelect.hpp"
#include "SoundPlayer.hpp"

#include <string.h>

namespace th095
{

// The track list uses title.anm; the descriptions use Supervisor::textAnm.
enum
{
    MUSIC_ROOM_DESCRIPTION_LINES = 8,
    MUSIC_ROOM_TEXT_COLOR = 0x00dfdfff,
    // Track titles and description lines appear one per interval.
    MUSIC_ROOM_FRAMES_PER_LINE = 2,
    MUSIC_ROOM_TRACK_REVEAL_FIRST_FRAME = 2,
    MUSIC_ROOM_TRACK_REVEAL_END_FRAME = 30,
    MUSIC_ROOM_DESCRIPTION_REVEAL_FIRST_FRAME = 10,
    MUSIC_ROOM_DESCRIPTION_REVEAL_END_FRAME =
        MUSIC_ROOM_DESCRIPTION_REVEAL_FIRST_FRAME +
        MUSIC_ROOM_DESCRIPTION_LINES * MUSIC_ROOM_FRAMES_PER_LINE,
};

enum MusicRoomAnmScript
{
    MUSIC_ROOM_ANM_SCRIPT_HEADING = 0x17,
    MUSIC_ROOM_ANM_SCRIPT_TRACK_FIRST = 0x83,
};

enum MusicRoomAnmInterrupt
{
    MUSIC_ROOM_ANM_DISMISS = 1,
    MUSIC_ROOM_ANM_SELECT_TRACK = 2,
    MUSIC_ROOM_ANM_DESELECT_TRACK = 3,
};

static __forceinline i32 MusicRoomTimerAtLeast(ZunTimer *timer, i32 value)
{
    return timer->current >= value;
}

static __forceinline i32 MusicRoomTimerChangedAndEven(ZunTimer *timer)
{
    return timer->current != timer->previous && timer->current % 2 == 0;
}

static __forceinline void MusicRoomCreateVmAt(FrontEndController *view, i32 scriptIndex)
{
    view->vmIds[scriptIndex] = view->sceneAnm->CreateVm(scriptIndex, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
}

static __forceinline void MusicRoomFreeCommentFile(FrontEndController *view)
{
    char *block = view->musicCommentFile;
    free(block);
}

static __forceinline u16 GetMusicRoomPressedButtons(u16 buttons)
{
    return g_ControllerInputSlots[0].pressed & buttons;
}

static __forceinline u16 IsMusicRoomMenuInputPressed(u16 buttons)
{
    return (u16)((GetMusicRoomPressedButtons(buttons) != 0) ||
                 ((g_ControllerInputSlots[0].repeat & buttons) != 0));
}

char *__fastcall SkipMusicCommentLine(char *cursor, i32 *remaining)
{
    char *current = cursor;

    while (*current != '\n' && *current != '\r' && *remaining != 0)
    {
        current++;
        (*remaining)--;
    }
    if (*remaining != 0)
    {
        while ((*current == '\n' || *current == '\r') && *remaining != 0)
        {
            current++;
            (*remaining)--;
        }
    }
    return current;
}

char *__fastcall ReadMusicCommentLine(char *destination, char *cursor,
                                      i32 *remaining)
{
    char *current = cursor;

    while (*current != '\n' && *current != '\r' && *remaining != 0)
    {
        current++;
        (*remaining)--;
    }
    if (*remaining != 0)
    {
        *current = '\0';
        strcpy(destination, cursor);
        current++;
        (*remaining)--;
        while ((*current == '\n' || *current == '\r') && *remaining != 0)
        {
            current++;
            (*remaining)--;
        }
    }
    return current;
}

i32 FrontEndController::UpdateMusicRoom()
{
    switch (this->state)
    {
    case MUSIC_ROOM_STATE_INITIALIZE:
    {
        this->groupCursor.Push();
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
        MusicRoomCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT);
        MusicRoomCreateVmAt(this, TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT);
        MusicRoomCreateVmAt(this, MUSIC_ROOM_ANM_SCRIPT_HEADING);

        // The track names and descriptions write to separate textures.
        g_Supervisor.textAnm->textures[0].Clear();
        this->sceneAnm->textures[TITLE_ANM_TEXTURE_MENU_CONTENT].Clear();

        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_DIM_IN_SUBMENU);
        this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_ENTER_SUBMENU);
        this->state = MUSIC_ROOM_STATE_TRACK_LIST_REVEAL;
        FrontEndResetTimer(&this->stateTimer);

        i32 fileSize;
        i32 count;
        char *text;
        count = 0;
        this->musicCommentFile = (char *)FileSystem::OpenFile(
            "sprt/musiccmt.txt", &fileSize, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
        if (this->musicCommentFile == NULL)
            goto exit_music_room;

        text = this->musicCommentFile;
        while (fileSize > 0)
        {
            if (*text == '#')
            {
                text = SkipMusicCommentLine(
                    text, &fileSize);
            }
            else if (*text == '@')
            {
                text = ReadMusicCommentLine(
                    this->musicTrackPaths[count],
                    text + 1, &fileSize);
                text = ReadMusicCommentLine(
                    this->musicTrackTitles[count],
                    text, &fileSize);
                for (i32 descriptionLine = 0; descriptionLine < MUSIC_ROOM_DESCRIPTION_LINES; descriptionLine++)
                {
                    text = ReadMusicCommentLine(
                        this->musicTrackDescriptions[count][descriptionLine],
                        text, &fileSize);
                }
                count++;
            }
            else
            {
                text = SkipMusicCommentLine(
                    text, &fileSize);
            }
        }

        for (i32 trackVmIndex = 0; trackVmIndex < count; trackVmIndex++)
            this->musicVms.tracks[trackVmIndex] =
                this->sceneAnm->CreateVm(
                    trackVmIndex + static_cast<i32>(MUSIC_ROOM_ANM_SCRIPT_TRACK_FIRST),
                    ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
        for (i32 descriptionVmIndex = 0; descriptionVmIndex < MUSIC_ROOM_DESCRIPTION_LINES; descriptionVmIndex++)
            this->musicVms.descriptions[descriptionVmIndex] =
                g_Supervisor.textAnm->CreateVm(
                    descriptionVmIndex + TEXT_ANM_SCRIPT_MUSIC_DESCRIPTION_FIRST, ANM_DRAW_LAYER_FIRST_FULL_WINDOW);
        this->musicTrackCount = count;
        this->groupCursor.count = count;
        this->groupCursor.Set(0);
    }

    case MUSIC_ROOM_STATE_TRACK_LIST_REVEAL:
    {
        if (MusicRoomTimerAtLeast(
                &this->stateTimer, MUSIC_ROOM_TRACK_REVEAL_FIRST_FRAME))
        {
            if (MusicRoomTimerChangedAndEven(&this->stateTimer))
            {
                i32 trackLine = (this->stateTimer.GetCurrent() -
                                 MUSIC_ROOM_TRACK_REVEAL_FIRST_FRAME) /
                                MUSIC_ROOM_FRAMES_PER_LINE;
                if (trackLine < this->musicTrackCount)
                {
                    AnmVm *trackVm =
                        this->musicVms.tracks[trackLine].GetVm();
                    SceneWriteText(g_AnmManager, trackVm, MUSIC_ROOM_TEXT_COLOR, 0,
                                   this->musicTrackTitles[trackLine]);
                    trackVm->pendingInterrupt =
                        (trackLine != this->groupCursor.GetCurrent()) +
                        static_cast<i32>(MUSIC_ROOM_ANM_SELECT_TRACK);
                }
            }
        }
        if (MusicRoomTimerAtLeast(
                &this->stateTimer, MUSIC_ROOM_TRACK_REVEAL_END_FRAME))
        {
            this->state = MUSIC_ROOM_STATE_INTERACTIVE;
            FrontEndResetTimer(&this->stateTimer);
        }
        break;
    }

    case MUSIC_ROOM_STATE_INTERACTIVE:
    {
        if (this->stateTimer < MUSIC_ROOM_DESCRIPTION_REVEAL_END_FRAME &&
            MusicRoomTimerAtLeast(
                &this->stateTimer, MUSIC_ROOM_DESCRIPTION_REVEAL_FIRST_FRAME))
        {
            if (MusicRoomTimerChangedAndEven(&this->stateTimer))
            {
                i32 descriptionLine =
                    (this->stateTimer.GetCurrent() -
                     MUSIC_ROOM_DESCRIPTION_REVEAL_FIRST_FRAME) /
                    MUSIC_ROOM_FRAMES_PER_LINE;
                if (descriptionLine < MUSIC_ROOM_DESCRIPTION_LINES)
                {
                    AnmVm *descriptionVm =
                        this->musicVms.descriptions[descriptionLine].GetVm();
                    SceneWriteText(
                        g_AnmManager, descriptionVm, MUSIC_ROOM_TEXT_COLOR, 0,
                        this->musicTrackDescriptions[this->groupCursor.GetCurrent()][descriptionLine]);
                    descriptionVm->pendingInterrupt = TEXT_ANM_MUSIC_DESCRIPTION_REVEAL;
                }
            }
        }

        this->groupCursor.SaveCurrent();
        if (IsMusicRoomMenuInputPressed(TH_BUTTON_UP))
            this->groupCursor.Move(-1);
        if (IsMusicRoomMenuInputPressed(TH_BUTTON_DOWN))
            this->groupCursor.Move(1);
        if (this->groupCursor.HasChanged())
        {
            g_SoundPlayer.PlaySoundByIdx(SOUND_MOVE_MENU, 0);
            for (i32 trackIndex = 0; trackIndex < this->musicTrackCount; trackIndex++)
            {
                AnmVm *trackVm = this->musicVms.tracks[trackIndex].GetVm();
                trackVm->pendingInterrupt =
                    (trackIndex != this->groupCursor.GetCurrent()) +
                    static_cast<i32>(MUSIC_ROOM_ANM_SELECT_TRACK);
            }
        }

        if (GetMusicRoomPressedButtons(TH_BUTTON_MENU_CONFIRM) != 0)
        {
            for (i32 descriptionIndex = 0; descriptionIndex < MUSIC_ROOM_DESCRIPTION_LINES; descriptionIndex++)
            {
                AnmVm *descriptionVm =
                    this->musicVms.descriptions[descriptionIndex].GetVm();
                descriptionVm->pendingInterrupt = TEXT_ANM_MUSIC_DESCRIPTION_HIDE;
            }
            FrontEndResetTimer(&this->stateTimer);
            g_Supervisor.LoadMusic(0, this->musicTrackPaths[this->groupCursor.GetCurrent()]);
            g_Supervisor.PlayMusic(0, 0);
            break;
        }

        if (GetMusicRoomPressedButtons(TH_BUTTON_MENU_CANCEL) != 0)
        {
        exit_music_room:
            if (this->musicCommentFile != NULL)
                MusicRoomFreeCommentFile(this);
            this->musicCommentFile = NULL;
            this->groupCursor.Pop();
            for (i32 trackIndex = 0; trackIndex < this->musicTrackCount; trackIndex++)
                this->musicVms.tracks[trackIndex].SetInterrupt(MUSIC_ROOM_ANM_DISMISS);
            for (i32 descriptionIndex = 0; descriptionIndex < MUSIC_ROOM_DESCRIPTION_LINES; descriptionIndex++)
                this->musicVms.descriptions[descriptionIndex].SetInterrupt(TEXT_ANM_MUSIC_DESCRIPTION_FADE_OUT);
            g_SoundPlayer.PlaySoundByIdx(SOUND_BACK, 0);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_LEFT, TITLE_ANM_BACKGROUND_FADE_OUT);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_SUBMENU_BACKGROUND_RIGHT, TITLE_ANM_BACKGROUND_FADE_OUT);
            MusicRoomCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_LEFT);
            MusicRoomCreateVmAt(this, TITLE_ANM_SCRIPT_MAIN_BACKGROUND_RIGHT);
            this->vmIds.SetInterrupt(MUSIC_ROOM_ANM_SCRIPT_HEADING, MUSIC_ROOM_ANM_DISMISS);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_JAPANESE_LOGO, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_ENGLISH_SUBTITLE, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_RESTORE_MAIN_MENU);
            this->vmIds.SetInterrupt(TITLE_ANM_SCRIPT_COPYRIGHT, TITLE_ANM_LOGO_RESTORE_MAIN_MENU);
            this->requestedState = FRONT_END_REQUESTED_STATE_MAIN_MENU;
            this->state = FRONT_END_MAIN_MENU_STATE_INITIALIZE;
            FrontEndResetTimer(&this->stateTimer);
            g_Supervisor.LoadMusic(0, "bgm/th095_00.wav");
            g_Supervisor.PlayMusic(0, 0);
        }
        break;
    }
    }
    return 0;
}

} // namespace th095
