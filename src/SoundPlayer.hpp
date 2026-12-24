#pragma once

#include <windows.h>
#include <mmreg.h>
#include <mmsystem.h>
#include <dsound.h>

#include "ZunResult.hpp"
#include "diffbuild.hpp"
#include "inttypes.hpp"
#include "zwave.hpp"

#define SOUNDPLAYER_SILENT_VOLUME (DSBVOLUME_MIN)
#define SOUNDPLAYER_MAX_VOLUME (DSBVOLUME_MIN / 2)
#define SOUNDPLAYER_VOLUME_RANGE (SOUNDPLAYER_MAX_VOLUME - SOUNDPLAYER_SILENT_VOLUME)

namespace th095
{

typedef ZunResult SoundPlayerResult;

// Wave files loaded into sound buffers.
enum { SOUND_BUFFER_COUNT = 37 };

// These IDs index g_SoundBufferIdxVol, not the wave list. Wave-based names
// identify entries whose gameplay role is not established. Entries sharing a
// wave can select different attenuation and metadata.
enum SoundIdx
{
    NO_SOUND = -1,
    SOUND_SHOOT = 0x00,
    SOUND_SHOOT_SOFT = 0x01,
    SOUND_ENEP_WAVE_0 = 0x02,
    SOUND_ENEP_WAVE_0_SOFT = 0x03,
    SOUND_PICHUN = 0x04,
    SOUND_POWER_WAVE_0 = 0x05,
    SOUND_POWER_WAVE_1 = 0x06,
    SOUND_TAN_WAVE_0_SOFT = 0x07,
    SOUND_TAN_WAVE_1_SOFT = 0x08,
    SOUND_TAN_WAVE_2_SOFT = 0x09,
    SOUND_SELECT = 0x0a,
    SOUND_BACK = 0x0b,
    SOUND_MOVE_MENU = 0x0c,
    SOUND_GUN_WAVE = 0x0d,
    SOUND_PHOTO_CARD_START = 0x0e,
    SOUND_PHOTO_CAPTURE_TRANSITION = 0x0f,
    SOUND_LASER_WAVE_0 = 0x10,
    SOUND_LASER_WAVE_1 = 0x11,
    SOUND_TOTAL_BOSS_DEATH = 0x12,
    SOUND_DAMAGE = 0x13,
    SOUND_ITEM = 0x14,
    SOUND_TAN_WAVE_0_LOUD = 0x15,
    SOUND_TAN_WAVE_1_LOUD = 0x16,
    SOUND_TAN_WAVE_2_LOUD = 0x17,
    SOUND_KIRA_WAVE_0 = 0x18,
    SOUND_KIRA_WAVE_1 = 0x19,
    SOUND_KIRA_WAVE_2 = 0x1a,
    SOUND_TIMEOUT = 0x1b,
    SOUND_GRAZE_LOUD = 0x1c,
    SOUND_POWERUP_WAVE = 0x1d,
    SOUND_GRAZE = 0x1e,
    SOUND_KIRA_WAVE_0_LOUD = 0x1f,
    SOUND_PAUSE = 0x20,
    SOUND_PHOTO_ACCEPTED = 0x21,
    SOUND_OPTION_WAVE = 0x22,
    SOUND_DAMAGE_WAVE_1 = 0x23,
    SOUND_TIMEOUT_URGENT = 0x24,
    SOUND_INVALID = 0x25,
    SOUND_PHOTO_TRANSITION_START = 0x26,
    SOUND_SLASH_WAVE_SOFT = 0x27,
    SOUND_SELECT_LOUD = 0x28,
    SOUND_TAKE_PHOTO = 0x29,
    SOUND_FOCUS_CHARGE = 0x2a,
    SOUND_CHARGE_FULL = 0x2b,
    SOUND_CAMERA_FOCUS = 0x2c,
    SOUND_PHOTO_PULSE = 0x2d,
    SOUND_TARGET_ACQUIRED = 0x2e,
};

// Entries in SoundIdx, not counting NO_SOUND.
enum { SOUND_COUNT = 0x2f };

struct SoundBufferIdxVolume
{
    i32 bufferIdx;
    i16 volume;
    i16 unconsumedMetadata;
};
C_ASSERT(sizeof(SoundBufferIdxVolume) == 0x8);
DIFFABLE_EXTERN_ARRAY(SoundBufferIdxVolume, SOUND_COUNT, g_SoundBufferIdxVol)
DIFFABLE_EXTERN_ARRAY(char *, SOUND_BUFFER_COUNT, g_SFXList)

struct SoundPlayerCommand
{
    i32 opcode;
    i32 argument;
    i32 step;
    char path[256];
};
C_ASSERT(sizeof(SoundPlayerCommand) == 0x10c);
C_ASSERT(offsetof(SoundPlayerCommand, step) == 0x8);
C_ASSERT(offsetof(SoundPlayerCommand, path) == 0xc);

enum SoundPlayerCommandOpcode
{
    SOUNDPLAYER_COMMAND_NONE = 0,
    SOUNDPLAYER_COMMAND_PRELOAD_BGM = 1,
    SOUNDPLAYER_COMMAND_LOAD_BGM = 2,
    SOUNDPLAYER_COMMAND_STOP_BGM = 3,
    SOUNDPLAYER_COMMAND_RELEASE_BGM = 4,
    SOUNDPLAYER_COMMAND_FADE_OUT = 5,
    SOUNDPLAYER_COMMAND_PAUSE = 6,
    SOUNDPLAYER_COMMAND_UNPAUSE = 7,
    SOUNDPLAYER_COMMAND_SET_VOLUME = 8,
};

#define NUM_SOUND_BUFFERS 128
#define NUM_BGM_SLOTS 16
#define SFX_QUEUE_LENGTH 12
#define BGM_QUEUE_LENGTH 31
// Pan requests kept per queued sound; the played pan is their average.
#define SFX_REQUESTS_PER_SOUND 128

enum
{
    // A queued request count below zero stops the sound instead.
    SOUND_STOP_REQUEST = -1,
    SOUNDPLAYER_VOLUME_PERCENT = 100,
    SOUNDPLAYER_TIMER_MILLISECONDS = 250,
    SOUNDPLAYER_THREAD_WAIT_MILLISECONDS = 100,
    SOUNDPLAYER_BGM_QUIT_WAIT_MILLISECONDS = 256,
    // DirectSound pan of a sound at the side edge of the playfield.
    SOUND_PAN_AT_PLAYFIELD_EDGE = 1000,
    // RIFF container layout.
    WAV_CHUNK_ID_SIZE = 4,
    WAV_CHUNK_HEADER_SIZE = 8,
    WAV_RIFF_HEADER_SIZE = 12,
};

class SoundPlayer
{
  public:
    SoundPlayer();

    SoundPlayerResult Initialize(HWND window);
    SoundPlayerResult RequestThreadStop();
    SoundPlayerResult JoinThread();
    SoundPlayerResult InitializeDSound(HWND window);
    SoundPlayerResult InitSoundBuffers();
    SoundPlayerResult Release();

    SoundPlayerResult LoadSound(i32 idx, char *path);
    SoundPlayerResult LoadSoundData(i32 idx, char *path);
    static WAVEFORMATEX *GetWavFormatData(u8 *soundData, char *formatString, i32 *formatSize,
                                          u32 fileSizeExcludingFormat);

    void QueueCommand(i32 opcode, i32 argument, char *path);
    i32 ProcessQueues();
    void PlaySoundByIdx(SoundIdx idx, i32 pan);
    void PlaySoundPositionedByIdx(SoundIdx idx, f32 pan);
    void StopSoundByIdx(SoundIdx idx);
    SoundPlayerResult StartBGM(char *path);
    SoundPlayerResult ReopenBGM(char *path);
    SoundPlayerResult PreloadBGM(i32 idx, char *path);
    SoundPlayerResult LoadBGM(i32 idx);
    void FreePreloadedBGM(i32 idx);
    void StopBGM();
    void FadeOut(f32 seconds)
    {
        if (this->bgm != NULL)
        {
            this->bgm->FadeOut(seconds);
        }
    }
    void FadeIn(f32 seconds)
    {
        if (this->bgm != NULL)
        {
            this->bgm->FadeIn(seconds);
        }
    }
    void PartialFadeOut(f32 seconds)
    {
        if (this->bgm != NULL)
        {
            this->bgm->PartialFadeOut(seconds);
        }
    }
    void PartialFadeIn(f32 seconds)
    {
        if (this->bgm != NULL)
        {
            this->bgm->PartialFadeIn(seconds);
        }
    }
    void Pause()
    {
        this->QueueCommand(SOUNDPLAYER_COMMAND_PAUSE, 0, "Pause");
    }
    void UnPause()
    {
        this->QueueCommand(SOUNDPLAYER_COMMAND_UNPAUSE, 0, "UnPause");
    }

    void UpdateFades();

    void QueueSetVolumeCommand()
    {
        this->QueueCommand(SOUNDPLAYER_COMMAND_SET_VOLUME, 0, "SetVol");
    }

    static DWORD WINAPI BGMPlayerThread(LPVOID lpThreadParameter);

    i32 GetFmtIndexByName(char *name);
    SoundPlayerResult LoadFmt(char *path);

    LPDIRECTSOUND8 directSound; // Borrowed from manager; no separate COM reference.
    i32 unconsumedDword04;
    LPDIRECTSOUNDBUFFER soundBuffers[NUM_SOUND_BUFFERS];
    LPDIRECTSOUNDBUFFER duplicateSoundBuffers[NUM_SOUND_BUFFERS];
    i32 unconsumedMetadataBySound[NUM_SOUND_BUFFERS];
    LPDIRECTSOUNDBUFFER initSoundBuffer;
    HWND gameWindow;
    CSoundManager *manager;
    DWORD bgmThreadId;
    HANDLE bgmThreadHandle;
    i32 unconsumedDword61C;
    i32 soundQueue[SFX_QUEUE_LENGTH];
    i32 soundQueueRequestCounts[SFX_QUEUE_LENGTH];
    u32 soundQueuePanData[SFX_QUEUE_LENGTH][SFX_REQUESTS_PER_SOUND];
    ThBgmFormat *bgmPreloadFmtData[NUM_BGM_SLOTS];
    LPBYTE bgmPreloadAllocations[NUM_BGM_SLOTS];
    LPBYTE bgmPreloadData[NUM_BGM_SLOTS];
    DWORD bgmPreloadAllocSizes[NUM_BGM_SLOTS];
    u32 loadedBgmSlot;
    ThBgmFormat *bgmFmtData;
    SoundPlayerCommand commandQueue[BGM_QUEUE_LENGTH + 1];
    char bgmFileNames[NUM_BGM_SLOTS][256];
    char currentBgmFileName[256];
    CStreamingSound *bgm;
    HANDLE bgmUpdateEvent;
    i32 unconsumedDword5210;
    u32 bgmFileBaseOffset;
    HANDLE initializationThreadHandle;
    HANDLE soundDataLoaderThreadHandle;
    DWORD initializationThreadId;
    i32 workerStopRequest;
    HWND initializationWindow;
    i32 initializationComplete;
    void *ownedMusicMetadata[SOUND_BUFFER_COUNT];
    i32 bgmVolume;
    i32 sfxVolume;
    i32 unconsumedBgmAttenuation;
};
C_ASSERT(sizeof(SoundPlayer) == 0x52d0);
C_ASSERT(offsetof(SoundPlayer, unconsumedDword04) == 0x4);
C_ASSERT(offsetof(SoundPlayer, unconsumedMetadataBySound) == 0x408);
C_ASSERT(offsetof(SoundPlayer, unconsumedDword61C) == 0x61c);
C_ASSERT(offsetof(SoundPlayer, soundQueue) == 0x620);
C_ASSERT(offsetof(SoundPlayer, soundQueueRequestCounts) == 0x650);
C_ASSERT(offsetof(SoundPlayer, soundQueuePanData) == 0x680);
C_ASSERT(offsetof(SoundPlayer, bgmPreloadFmtData) == 0x1e80);
C_ASSERT(offsetof(SoundPlayer, bgmPreloadAllocations) == 0x1ec0);
C_ASSERT(offsetof(SoundPlayer, bgmPreloadData) == 0x1f00);
C_ASSERT(offsetof(SoundPlayer, bgmPreloadAllocSizes) == 0x1f40);
C_ASSERT(offsetof(SoundPlayer, loadedBgmSlot) == 0x1f80);
C_ASSERT(offsetof(SoundPlayer, unconsumedDword5210) == 0x5210);
C_ASSERT(offsetof(SoundPlayer, bgmFileBaseOffset) == 0x5214);
C_ASSERT(offsetof(SoundPlayer, initializationThreadHandle) == 0x5218);
C_ASSERT(offsetof(SoundPlayer, soundDataLoaderThreadHandle) == 0x521c);
C_ASSERT(offsetof(SoundPlayer, initializationThreadId) == 0x5220);
C_ASSERT(offsetof(SoundPlayer, initializationWindow) == 0x5228);
C_ASSERT(offsetof(SoundPlayer, workerStopRequest) == 0x5224);
C_ASSERT(offsetof(SoundPlayer, ownedMusicMetadata) == 0x5230);
C_ASSERT(offsetof(SoundPlayer, bgmVolume) == 0x52c4);
C_ASSERT(offsetof(SoundPlayer, unconsumedBgmAttenuation) == 0x52cc);

DIFFABLE_EXTERN(SoundPlayer, g_SoundPlayer)

void __fastcall SoundPlayerWorkerThread(SoundPlayer *soundPlayer);
HANDLE StartSoundLoadThread();
void __fastcall SoundDataLoaderThread(SoundPlayer *soundPlayer);
}; // namespace th095
