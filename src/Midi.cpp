#include "inttypes.hpp"
#include "FileOpenSource.hpp"
#include <windows.h>
#include <mmreg.h>
#include <mmsystem.h>

#include "Global.hpp"
#include "Midi.hpp"
#include "SupervisorRuntime.hpp"
#include "utils.hpp"

// MidiOutput's retail ABI uses the global ZunResult enum in both exact and
// production builds; keep its success/error constants on that same identity.
#define ZUN_SUCCESS TH095_LEGACY_ZUN_SUCCESS
#define ZUN_ERROR TH095_LEGACY_ZUN_ERROR

namespace th095
{

// TH095 inlines the 32-bit endian swap inside ParseFile; there is no standalone
// Ntohl target body between ParseFile and LoadTracks.
static __forceinline u32 ParseMidiNtohl(u32 val)
{
    u8 tmp[4];
    tmp[0] = ((u8 *)&val)[3];
    tmp[1] = ((u8 *)&val)[2];
    tmp[2] = ((u8 *)&val)[1];
    tmp[3] = ((u8 *)&val)[0];
    return *(const u32 *)tmp;
}

DIFFABLE_STATIC(LARGE_INTEGER, g_DummyMidiTimerPerformanceCounter);

void MidiTimer::OnTimerElapsed()
{
}

MidiDevice::MidiDevice()
{
    handle = NULL;
    this->deviceId = 0;
}

// FUNCTION: TH095 0x00421E00; TH08 Midi.cpp is the source-shape oracle.
MidiDevice::~MidiDevice()
{
    Close();
}

// FUNCTION: TH095 0x00421E20; TH08 Midi.cpp is the source-shape oracle.
BOOL MidiDevice::OpenDevice(UINT uDeviceId)
{
    if (handle != NULL)
    {
        if (this->deviceId != uDeviceId)
        {
            Close();
        }
        else
        {
            return FALSE;
        }
    }

    this->deviceId = uDeviceId;

    return midiOutOpen(&handle, uDeviceId, reinterpret_cast<DWORD_PTR>(g_Supervisor.gameWindow), NULL, CALLBACK_WINDOW) !=
           MMSYSERR_NOERROR;
}

// FUNCTION: TH095 0x00421E80; TH08 Midi.cpp is the source-shape oracle.
MidiResult MidiDevice::Close()
{
    if (handle == NULL)
    {
        return ZUN_ERROR;
    }

    midiOutReset(handle);
    midiOutClose(handle);
    handle = NULL;

    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00421EC0; TH08 Midi.cpp is the source-shape oracle.
BOOL MidiDevice::SendLongMsg(LPMIDIHDR pmh)
{
    if (handle == NULL)
    {
        return FALSE;
    }
    else
    {
        if (midiOutPrepareHeader(handle, pmh, sizeof(*pmh)) != MMSYSERR_NOERROR)
        {
            return TRUE;
        }

        return midiOutLongMsg(handle, pmh, sizeof(*pmh)) != MMSYSERR_NOERROR;
    }
}

union MidiShortMsg {
    struct
    {
        u8 midiStatus;
        i8 firstByte;
        i8 secondByte;
        i8 unused;
    } msg;
    DWORD dwMsg;
};

// FUNCTION: TH095 0x00421F10; TH08 Midi.cpp is the source-shape oracle.
BOOL MidiDevice::SendShortMsg(u8 midiStatus, u8 firstByte, u8 secondByte)
{
    MidiShortMsg pkt;

    if (handle == NULL)
    {
        return FALSE;
    }
    else
    {
        pkt.msg.midiStatus = midiStatus;
        pkt.msg.firstByte = firstByte;
        pkt.msg.secondByte = secondByte;
        return midiOutShortMsg(handle, pkt.dwMsg) != MMSYSERR_NOERROR;
    }
}

// FUNCTION: TH095 0x00421F60; TH08 Midi.cpp is the source-shape oracle.
MidiTimer::MidiTimer()
{
    timeGetDevCaps(&this->timeCaps, sizeof(TIMECAPS));
    this->timerId = 0;
}

// FUNCTION: TH095 0x00421F90; TH08 Midi.cpp is the source-shape oracle.
MidiTimer::~MidiTimer()
{
    StopTimerImpl();
    timeEndPeriod(this->timeCaps.wPeriodMin);
}

// FUNCTION: TH095 0x00421FC0; TH08 Midi.cpp is the source-shape oracle.
UINT MidiTimer::StartTimerImpl(u32 delay, LPTIMECALLBACK cb, DWORD_PTR data)
{
    StopTimerImpl();
    timeBeginPeriod(this->timeCaps.wPeriodMin);

    if (cb != NULL)
    {
        this->timerId = timeSetEvent(delay, this->timeCaps.wPeriodMin, cb, data, TIME_PERIODIC);
    }
    else
    {
        this->timerId = timeSetEvent(delay, this->timeCaps.wPeriodMin, (LPTIMECALLBACK)MidiTimer::DefaultTimerCallback,
                                     (DWORD_PTR)this, TIME_PERIODIC);
    }

    return this->timerId;
}

// FUNCTION: TH095 0x00422040; TH08 Midi.cpp is the source-shape oracle.
BOOL MidiTimer::StopTimerImpl()
{
    if (this->timerId != 0)
    {
        timeKillEvent(this->timerId);
    }
    timeEndPeriod(this->timeCaps.wPeriodMin);
    this->timerId = 0;
    return TRUE;
}

// FUNCTION: TH095 0x00422080; TH08 Midi.cpp is the source-shape oracle.
void CALLBACK MidiTimer::DefaultTimerCallback(u32 uTimerID, u32 uMsg, DWORD_PTR dwUser, DWORD_PTR dw1, DWORD_PTR dw2)
{
    MidiTimer *timer = (MidiTimer *)dwUser;
    timer->OnTimerElapsed();
}

// FUNCTION: TH095 0x004220A0; TH08 Midi.cpp is the source-shape oracle.
u16 MidiOutput::Ntohs(u16 val)
{
    u8 tmp[2];

    tmp[0] = ((u8 *)&val)[1];
    tmp[1] = ((u8 *)&val)[0];

    return *(const u16 *)(&tmp);
}

// FUNCTION: TH095 0x004220C0; TH08 Midi.cpp is the source-shape oracle.
u32 MidiOutput::SkipVariableLength(LPBYTE *curTrackDataCursor)
{
    u32 length;
    u8 tmp;

    length = 0;
    do
    {
        tmp = **curTrackDataCursor;
        *curTrackDataCursor = *curTrackDataCursor + 1;
        length = length * MIDI_VARIABLE_LENGTH_CONTINUES + (tmp & MIDI_VARIABLE_LENGTH_BITS);
    } while ((tmp & MIDI_VARIABLE_LENGTH_CONTINUES) != 0);

    return length;
}

// FUNCTION: TH095 0x00422110; TH08 Midi.cpp is the source-shape oracle.
MidiOutput::~MidiOutput()
{
    StopPlayback();
    ClearTracks();
    for (i32 i = 0; i < MIDI_FILE_SLOT_COUNT; i++)
    {
        ReleaseFileData(i);
    }
}

// FUNCTION: TH095 0x004221B0; TH08 Midi.cpp is the source-shape oracle.
MidiResult MidiOutput::ReadFileData(int idx, LPCSTR path)
{
    if (this->activeFileIndex == idx)
    {
        StopPlayback();
    }

    ReleaseFileData(idx);

    this->fileData[idx] = FileSystem::OpenFile(path, NULL, FileSystem::FILE_OPEN_ARCHIVE_ENTRY);
    if (this->fileData[idx] == NULL)
    {
        g_GameErrorContext.Log("error : MIDI File " "\x82\xaa\x93\xc7\x82\xdd\x8d\x9e\x82\xdf\x82\xc8\x82\xa2" " %s \r" "v\r\n", path);
        return ZUN_ERROR;
    }

    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00422230; TH08 Midi.cpp is the source-shape oracle.
void MidiOutput::ReleaseFileData(int idx)
{
    ZunMemory::Free(this->fileData[idx]);
    this->fileData[idx] = NULL;
}

// FUNCTION: TH095 0x00422270; TH08 Midi.cpp is the source-shape oracle.
void MidiOutput::ClearTracks()
{
    for (i32 trackIndex = 0; trackIndex < this->numTracks; trackIndex++)
    {
        ZunMemory::Free(this->tracks[trackIndex].data);
    }

    ZunMemory::Free(this->tracks);
    this->tracks = NULL;
    this->numTracks = 0;
}

// FUNCTION: TH095 0x00422300; TH08 Midi.cpp provides the source/var-order ancestry.
MidiResult MidiOutput::ParseFile(int fileIdx)
{
    // The complete 0x24 source-order record reproduces TH08's documented
    // var_order under stock VC7.1. parseFileData is intentionally store-only:
    // TH08 source contains the snapshot and the TH095 target independently
    // preserves its EBP-0x10 store. It is provenance evidence, not padding.
    LPBYTE afterHeader;
    u32 chunkLength;
    u8 chunk[MIDI_CHUNK_HEADER_SIZE];
    u32 chunkBytes;
    LPBYTE fileData;
    LPBYTE parseCurrentTrack;
    LPBYTE position;
    i32 trackCounter;


    ClearTracks();
    position = this->fileData[fileIdx];
    fileData = position;
    if (position == NULL)
    {
        utils::DebugPrint(
            "\x65\x72\x72\x6f\x72\x20\x3a\x20\x82\xdc\x82\xbe\x4d\x49\x44\x49"
            "\x82\xaa\x93\xc7\x82\xdd\x8d\x9e\x82\xdc\x82\xea\x82\xc4\x82\xa2"
            "\x82\xc8\x82\xa2\x82\xcc\x82\xc9\x8d\xc4\x90\xb6\x82\xb5\x82\xe6"
            "\x82\xa4\x82\xc6\x82\xb5\x82\xc4\x82\xa2\x82\xe9\x0d\x0a");
        return ZUN_ERROR;
    }

    memcpy(&chunk, position, sizeof(chunk));
    position += sizeof(chunk);
    chunkBytes = ParseMidiNtohl(*(u32 *)(&chunk[MIDI_CHUNK_TAG_SIZE]));

    afterHeader = position;
    position += chunkBytes;

    this->fileFormat = MidiOutput::Ntohs(*(u16 *)afterHeader);
    this->ticksPerQuarterNote =
        MidiOutput::Ntohs(*(u16 *)(afterHeader + MIDI_HEADER_DIVISION_OFFSET));
    this->numTracks =
        MidiOutput::Ntohs(*(u16 *)(afterHeader + MIDI_HEADER_TRACK_COUNT_OFFSET));

    this->tracks = (MidiTrack *)ZunMemory::Alloc(
        sizeof(MidiTrack) * this->numTracks);
    memset(this->tracks, 0, sizeof(MidiTrack) * this->numTracks);
    for (trackCounter = 0; trackCounter < this->numTracks; trackCounter += 1)
    {
        parseCurrentTrack = position;
        position += MIDI_CHUNK_HEADER_SIZE;

        chunkLength = ParseMidiNtohl(*(u32 *)&parseCurrentTrack[MIDI_CHUNK_TAG_SIZE]);
        this->tracks[trackCounter].dataSize = chunkLength;
        this->tracks[trackCounter].data =
            (LPBYTE)ZunMemory::Alloc(chunkLength);
        this->tracks[trackCounter].trackPlaying = TRUE;
        memcpy(this->tracks[trackCounter].data, position, chunkLength);
        position += chunkLength;
    }
    this->microsecondsPerQuarterNote = MIDI_DEFAULT_MICROSECONDS_PER_QUARTER;
    this->activeFileIndex = fileIdx;
    utils::DebugPrint(" midi open %d\n", fileIdx);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00422530; TH08 Midi.cpp is the source-shape oracle.
void MidiOutput::LoadTracks()
{
    i32 trackIndex;
    MidiTrack *track = this->tracks;

    this->fadeOutVolumeMultiplier = 1.0;
    this->resetOnlyFadeState2DC = 0;
    this->fadeOutActive = FALSE;
    this->elapsedMillisecondsAtCurrentTempo = 0;
    this->elapsedTicksBeforeTempoChange = 0;

    for (trackIndex = 0; trackIndex < this->numTracks; trackIndex++, track++)
    {
        track->cursor = track->data;
        track->loopCursor = track->cursor;
        track->trackPlaying = TRUE;
        track->nextEventTick = MidiOutput::SkipVariableLength(&track->cursor);
    }
}

// FUNCTION: TH095 0x00422600; TH08 Midi.cpp is the source-shape oracle.
MidiResult MidiOutput::Play()
{
    if (this->tracks == NULL)
    {
        return ZUN_ERROR;
    }

    LoadTracks();
    this->outputDevice.OpenDevice(MIDI_MAPPER);
    StartTimerImpl(MIDI_PLAYBACK_TIMER_MILLISECONDS, NULL, NULL);
    utils::DebugPrint(" midi play\n");

    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00422660; TH08 Midi.cpp is the source-shape oracle.
MidiResult MidiOutput::StopPlayback()
{
    if (this->tracks == NULL)
    {
        return ZUN_ERROR;
    }

    for (i32 i = 0; i < ARRAY_SIZE_SIGNED(this->pendingLongMessageHeaders); i++)
    {
        if (this->pendingLongMessageHeaders[i] != NULL)
        {
            UnprepareHeader(this->pendingLongMessageHeaders[i]);
        }
    }

    StopTimerImpl();
    this->outputDevice.Close();
    this->activeFileIndex = MIDI_NO_ACTIVE_FILE;

    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x004226E0; TH08 Midi.cpp is the source-shape oracle.
MidiResult MidiOutput::UnprepareHeader(LPMIDIHDR pmh)
{
    if (pmh == NULL)
    {
        utils::DebugPrint("error :\r\n");
    }

    if (this->outputDevice.handle == NULL)
    {
        utils::DebugPrint("error :\r\n");
    }

    for (i32 i = 0; i < ARRAY_SIZE_SIGNED(this->pendingLongMessageHeaders); i++)
    {
        if (this->pendingLongMessageHeaders[i] == pmh)
        {
            this->pendingLongMessageHeaders[i] = NULL;
            goto success;
        }
    }

    return ZUN_ERROR;

success:
    MMRESULT res = midiOutUnprepareHeader(this->outputDevice.handle, pmh, sizeof(*pmh));
    if (res != MMSYSERR_NOERROR)
    {
        utils::DebugPrint("error :\r\n");
    }

    ZunMemory::Free(pmh->lpData);
    ZunMemory::Free(pmh);
    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x004227B0; TH08 Midi.cpp is the source-shape oracle.
MidiResult MidiOutput::SetFadeOut(u32 ms)
{
    this->fadeOutVolumeMultiplier = 0.0;
    this->fadeOutDurationMs = ms;
    this->fadeOutElapsedMs = 0;
    this->resetOnlyFadeState2DC = 0;
    this->fadeOutActive = TRUE;

    return ZUN_SUCCESS;
}

// FUNCTION: TH095 0x00422800; TH08 Midi.cpp provides timer-loop ancestry.
void MidiOutput::OnTimerElapsed()
{
    BOOL foundActiveTrack = FALSE;
    ULONGLONG currentPlaybackTick =
        this->elapsedTicksBeforeTempoChange +
        (this->elapsedMillisecondsAtCurrentTempo *
         this->ticksPerQuarterNote * 1000) /
            this->microsecondsPerQuarterNote;

    if (this->fadeOutActive != FALSE)
    {
        if (this->fadeOutElapsedMs < this->fadeOutDurationMs)
        {
            this->fadeOutVolumeMultiplier =
                1.0f - (f32)this->fadeOutElapsedMs /
                           (f32)this->fadeOutDurationMs;
            if ((u32)(this->fadeOutVolumeMultiplier * MIDI_FADE_VOLUME_STEPS) !=
                this->fadeOutLastSetVolume)
            {
                FadeOutSetVolume(0);
            }
            this->fadeOutLastSetVolume =
                this->fadeOutVolumeMultiplier * MIDI_FADE_VOLUME_STEPS;
            this->fadeOutElapsedMs++;
        }
        else
        {
            this->fadeOutVolumeMultiplier = 0.0;
            return;
        }
    }

    i32 trackIndex;
    for (trackIndex = 0; trackIndex < this->numTracks; trackIndex++)
    {
        if (this->tracks[trackIndex].trackPlaying)
        {
            foundActiveTrack = TRUE;
            while (this->tracks[trackIndex].trackPlaying)
            {
                if (this->tracks[trackIndex].nextEventTick <=
                    currentPlaybackTick)
                {
                    ProcessMsg(&this->tracks[trackIndex]);
                    currentPlaybackTick =
                        this->elapsedTicksBeforeTempoChange +
                        (this->elapsedMillisecondsAtCurrentTempo *
                         this->ticksPerQuarterNote * 1000 /
                         this->microsecondsPerQuarterNote);
                    continue;
                }
                break;
            }
        }
    }
    this->elapsedMillisecondsAtCurrentTempo++;
    if (!foundActiveTrack)
    {
        LoadTracks();
    }
}

// FUNCTION: TH095 0x00422A70; TH08 Midi.cpp provides semantic/var-order ancestry.
// Partition a status byte without treating every F-group value as SysEx.
enum
{
    MIDI_STATUS_TYPE_MASK = 0xf0,
    MIDI_STATUS_CHANNEL_MASK = 0x0f,
    MIDI_STATUS_SYSTEM_GROUP = 0xf0,
    MIDI_FILE_META_EVENT_PREFIX = 0xff,
};

void MidiOutput::ProcessMsg(MidiTrack *track)
{
    // VC7.1 places locals by identifier bucket, then declaration order; these
    // declarations run from the deepest retail slot to the shallowest.
    MidiTrack *resetCursor;
    MidiTrack *checkpointTrack;
    i32 currentTempo;
    u8 metaEventType;
    LPMIDIHDR newHeader;
    i32 eventDataLength;
    u8 eventData1;
    u8 statusValue;
    u8 eventKind;
    u8 channel;
    i32 outputVolume;
    u8 dataByte2;
    i32 i;
    i32 nextEventDeltaTicks;

    statusValue = *track->cursor;
    if (statusValue < MIDI_OPCODE_NOTE_OFF)
    {
        statusValue = track->runningStatus;
    }
    else
    {
        track->cursor += 1;
    }
    eventKind = statusValue & MIDI_STATUS_TYPE_MASK;
    channel = statusValue & MIDI_STATUS_CHANNEL_MASK;

    switch (eventKind)
    {
    case MIDI_STATUS_SYSTEM_GROUP:
        if (statusValue == MIDI_OPCODE_SYSTEM_EXCLUSIVE)
        {
            if (this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor] != NULL)
            {
                UnprepareHeader(this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor]);
            }

            size_t headerAllocationSize = sizeof(MIDIHDR);
            newHeader = this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor] =
                (LPMIDIHDR)malloc(headerAllocationSize);
            eventDataLength = MidiOutput::SkipVariableLength(&track->cursor);
            memset(newHeader, 0, sizeof(MIDIHDR));
            newHeader->lpData = (LPSTR)malloc(eventDataLength + 1);
            newHeader->lpData[0] = MIDI_OPCODE_SYSTEM_EXCLUSIVE;
            newHeader->dwFlags = 0;
            newHeader->dwBufferLength = eventDataLength + 1;
            for (i = 0; i < eventDataLength; i++)
            {
                newHeader->lpData[i + 1] = *track->cursor;
                track->cursor++;
            }
            if (this->outputDevice.SendLongMsg(newHeader))
            {
                void *longMessageData = newHeader->lpData;
                free(longMessageData);
                free(newHeader);
                this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor] = NULL;
            }
            this->pendingLongMessageHeaderCursor += 1;
            this->pendingLongMessageHeaderCursor = this->pendingLongMessageHeaderCursor % MIDI_LONG_MESSAGE_SLOT_COUNT;
        }
        else if (statusValue == MIDI_FILE_META_EVENT_PREFIX)
        {
            // In a standard MIDI file, 0xff introduces a meta-event.
            // It is not a system reset to send to the MIDI device.
            metaEventType = *track->cursor;
            track->cursor += 1;
            eventDataLength = MidiOutput::SkipVariableLength(&track->cursor);
            // End of Track meta-event.
            if (metaEventType == MIDI_META_END_OF_TRACK)
            {
                track->trackPlaying = 0;
                return;
            }
            // Set Tempo meta-event.
            if (metaEventType == MIDI_META_SET_TEMPO)
            {
                this->elapsedTicksBeforeTempoChange +=
                    (this->elapsedMillisecondsAtCurrentTempo * this->ticksPerQuarterNote * 1000 /
                     this->microsecondsPerQuarterNote);
                this->elapsedMillisecondsAtCurrentTempo = 0;
                this->microsecondsPerQuarterNote = 0;
                for (i = 0; i < eventDataLength; i += 1)
                {
                    this->microsecondsPerQuarterNote +=
                        this->microsecondsPerQuarterNote * 0x100 + *track->cursor;
                    track->cursor += 1;
                }
                currentTempo = MIDI_MICROSECONDS_PER_MINUTE / this->microsecondsPerQuarterNote;
                break;
            }
            track->cursor = track->cursor + eventDataLength;
        }
        break;
    case MIDI_OPCODE_NOTE_OFF:
    case MIDI_OPCODE_NOTE_ON:
    case MIDI_OPCODE_POLYPHONIC_AFTERTOUCH:
    case MIDI_OPCODE_CONTROL_CHANGE:
    case MIDI_OPCODE_PITCH_BEND_CHANGE:
        eventData1 = *track->cursor;
        track->cursor += 1;
        dataByte2 = *track->cursor;
        track->cursor += 1;
        break;
    case MIDI_OPCODE_PROGRAM_CHANGE:
    case MIDI_OPCODE_CHANNEL_AFTERTOUCH:
        eventData1 = *track->cursor;
        track->cursor += 1;
        dataByte2 = 0;
        break;
    }
    switch (eventKind)
    {
    case MIDI_OPCODE_NOTE_ON:
        if (dataByte2 != 0)
        {
            eventData1 += this->noteTranspose;
            this->channels[channel].keyPressedFlags[eventData1 >> 3] |= (u8)(1 << (eventData1 & 7));
            break;
        }
    case MIDI_OPCODE_NOTE_OFF:
        eventData1 += this->noteTranspose;
        this->channels[channel].keyPressedFlags[eventData1 >> 3] &= (u8)(~(1 << (eventData1 & 7)));
        break;
    case MIDI_OPCODE_PROGRAM_CHANGE:
        // Program Change
        this->channels[channel].instrument = eventData1;
        break;
    case MIDI_OPCODE_CONTROL_CHANGE:
        switch (eventData1)
        {
        case MIDI_CONTROLLER_BANK_SELECT:
            // Bank Select
            this->channels[channel].instrumentBank = dataByte2;
            break;
        case MIDI_CONTROLLER_CHANNEL_VOLUME:
            // Channel Volume
            this->channels[channel].channelVolume = dataByte2;
            outputVolume = (f32)dataByte2 * this->fadeOutVolumeMultiplier;
            if (outputVolume < 0)
            {
                outputVolume = 0;
            }
            else if (MIDI_MAXIMUM_DATA_VALUE < outputVolume)
            {
                outputVolume = MIDI_MAXIMUM_DATA_VALUE;
            }
            dataByte2 = this->channels[channel].modifiedVolume = outputVolume;
            break;
        case MIDI_CONTROLLER_EFFECT_ONE_DEPTH:
            // Effects 1 Depth
            this->channels[channel].effectOneDepth = dataByte2;
            break;
        case MIDI_CONTROLLER_EFFECT_THREE_DEPTH:
            // Effects 3 Depth
            this->channels[channel].effectThreeDepth = dataByte2;
            break;
        case MIDI_CONTROLLER_PAN:
            // Pan
            this->channels[channel].pan = dataByte2;
            break;
        case MIDI_CONTROLLER_LOOP_CHECKPOINT:
            // TH095 uses controller 2 to snapshot every track plus global tempo/time.
            for (checkpointTrack = &this->tracks[0], i = 0;
                 i < this->numTracks;
                 i += 1, checkpointTrack += 1)
            {
                checkpointTrack->loopCursor = checkpointTrack->cursor;
                checkpointTrack->loopNextEventTick = checkpointTrack->nextEventTick;
            }
            this->tempoAtLoopPoint = this->microsecondsPerQuarterNote;
            this->elapsedMillisecondsAtLoopPoint = this->elapsedMillisecondsAtCurrentTempo;
            this->elapsedTicksAtLoopPoint = this->elapsedTicksBeforeTempoChange;
            break;
        case MIDI_CONTROLLER_LOOP_RESTORE:
            // TH095 uses controller 4 to restore the saved loop scheduler state.
            for (resetCursor = &this->tracks[0], i = 0;
                 i < this->numTracks;
                 i += 1, resetCursor += 1)
            {
                resetCursor->cursor = (byte *)resetCursor->loopCursor;
                resetCursor->nextEventTick = resetCursor->loopNextEventTick;
            }
            this->microsecondsPerQuarterNote = this->tempoAtLoopPoint;
            this->elapsedMillisecondsAtCurrentTempo = this->elapsedMillisecondsAtLoopPoint;
            this->elapsedTicksBeforeTempoChange = this->elapsedTicksAtLoopPoint;
        }
        break;
    }
    if (statusValue < MIDI_STATUS_SYSTEM_GROUP)
    {
        this->outputDevice.SendShortMsg(statusValue, eventData1, dataByte2);
    }
    track->runningStatus = statusValue;
    nextEventDeltaTicks = MidiOutput::SkipVariableLength(&track->cursor);
    track->nextEventTick = track->nextEventTick + nextEventDeltaTicks;
}

// FUNCTION: TH095 0x00423310; TH08 Midi.cpp provides fade-loop ancestry.
void MidiOutput::FadeOutSetVolume(i32 volumeOffset)
{
    i32 clamped;
    u32 status;
    u32 fadeVolumeByte;
    i32 channel;
    i32 controlNumber;


    if (this->volumeUpdatesSuppressed != 0)
    {
        return;
    }
    controlNumber = MIDI_CONTROLLER_CHANNEL_VOLUME;
    for (channel = 0;
         channel < ARRAY_SIZE_SIGNED(this->channels);
         channel += 1)
    {
        status = (u8)(channel + MIDI_OPCODE_CONTROL_CHANGE);
        clamped =
            (i32)(this->channels[channel].channelVolume *
                  this->fadeOutVolumeMultiplier) +
            volumeOffset;
        if (clamped < 0)
        {
            clamped = 0;
        }
        else if (clamped > MIDI_MAXIMUM_DATA_VALUE)
        {
            clamped = MIDI_MAXIMUM_DATA_VALUE;
        }
        fadeVolumeByte = (u8)clamped;
        this->outputDevice.SendShortMsg(
            status, controlNumber, fadeVolumeByte);
    }
    return;
}

// FUNCTION: TH095 0x004233D0; TH08 Midi.cpp is the source-shape oracle.
void DummyMidiTimer::OnTimerElapsed()
{
    QueryPerformanceCounter(&g_DummyMidiTimerPerformanceCounter);
}

// FUNCTION: TH095 0x004233F0; TH08 Midi.cpp is the source-shape oracle.
void MidiTimer::StartTimer()
{
    StartTimerImpl(MIDI_DEFAULT_TIMER_MILLISECONDS, NULL, NULL);
}

// FUNCTION: TH095 0x00423410; TH08 Midi.cpp is the source-shape oracle.
void MidiTimer::StopTimer()
{
    StopTimerImpl();
}

}; // namespace th095
