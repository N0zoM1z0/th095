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
        length = length * 0x80 + (tmp & 0x7f);
    } while ((tmp & 0x80) != 0);

    return length;
}

// FUNCTION: TH095 0x00422110; TH08 Midi.cpp is the source-shape oracle.
MidiOutput::~MidiOutput()
{
    StopPlayback();
    ClearTracks();
    for (i32 i = 0; i < 32; i++)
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
    struct MidiParseLocals
    {
        LPBYTE parseEndOfHeader;
        u32 parseTrackLength;
        u8 parseHdrRaw[8];
        u32 parseHdrLength;
        LPBYTE parseFileData;
        LPBYTE parseCurrentTrack;
        LPBYTE parseCursor;
        i32 parseTrackIndex;
    } locals;


    ClearTracks();
    locals.parseCursor = this->fileData[fileIdx];
    locals.parseFileData = locals.parseCursor;
    if (locals.parseCursor == NULL)
    {
        utils::DebugPrint(
            "\x65\x72\x72\x6f\x72\x20\x3a\x20\x82\xdc\x82\xbe\x4d\x49\x44\x49"
            "\x82\xaa\x93\xc7\x82\xdd\x8d\x9e\x82\xdc\x82\xea\x82\xc4\x82\xa2"
            "\x82\xc8\x82\xa2\x82\xcc\x82\xc9\x8d\xc4\x90\xb6\x82\xb5\x82\xe6"
            "\x82\xa4\x82\xc6\x82\xb5\x82\xc4\x82\xa2\x82\xe9\x0d\x0a");
        return ZUN_ERROR;
    }

    memcpy(&locals.parseHdrRaw, locals.parseCursor, 8);
    locals.parseCursor += sizeof(locals.parseHdrRaw);
    locals.parseHdrLength = ParseMidiNtohl(*(u32 *)(&locals.parseHdrRaw[4]));

    locals.parseEndOfHeader = locals.parseCursor;
    locals.parseCursor += locals.parseHdrLength;

    this->fileFormat = MidiOutput::Ntohs(*(u16 *)locals.parseEndOfHeader);
    this->ticksPerQuarterNote =
        MidiOutput::Ntohs(*(u16 *)(locals.parseEndOfHeader + 4));
    this->numTracks =
        MidiOutput::Ntohs(*(u16 *)(locals.parseEndOfHeader + 2));

    this->tracks = (MidiTrack *)ZunMemory::Alloc(
        sizeof(MidiTrack) * this->numTracks);
    memset(this->tracks, 0, sizeof(MidiTrack) * this->numTracks);
    for (locals.parseTrackIndex = 0; locals.parseTrackIndex < this->numTracks; locals.parseTrackIndex += 1)
    {
        locals.parseCurrentTrack = locals.parseCursor;
        locals.parseCursor += 8;

        locals.parseTrackLength = ParseMidiNtohl(*(u32 *)&locals.parseCurrentTrack[4]);
        this->tracks[locals.parseTrackIndex].dataSize = locals.parseTrackLength;
        this->tracks[locals.parseTrackIndex].data =
            (LPBYTE)ZunMemory::Alloc(locals.parseTrackLength);
        this->tracks[locals.parseTrackIndex].trackPlaying = TRUE;
        memcpy(this->tracks[locals.parseTrackIndex].data, locals.parseCursor, locals.parseTrackLength);
        locals.parseCursor += locals.parseTrackLength;
    }
    this->microsecondsPerQuarterNote = 1000000;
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
    StartTimerImpl(1, NULL, NULL);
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
    this->activeFileIndex = -1;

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
            if ((u32)(this->fadeOutVolumeMultiplier * 128.0f) !=
                this->fadeOutLastSetVolume)
            {
                FadeOutSetVolume(0);
            }
            this->fadeOutLastSetVolume =
                this->fadeOutVolumeMultiplier * 128.0f;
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
    // VC7.1 places locals by identifier bucket; these names give the retail
    // frame. The aggregate keeps the decoded event fields in one block.
    struct MidiEventFields
    {
        LPMIDIHDR longMessageHeader;
        i32 eventDataLength;
        u8 eventData1;
        u8 statusByte;
        u8 messageType;
        u8 channel;
        i32 adjustedChannelVolume;
    } currentEvent;
    i32 i;
    i32 nextEventDeltaTicks;
    MidiTrack *resetTrack;
    MidiTrack *loopCheckpointTrack;
    u8 dataByte2;
    u8 metaEvent;
    i32 bpm;

    currentEvent.statusByte = *track->cursor;
    if (currentEvent.statusByte < MIDI_OPCODE_NOTE_OFF)
    {
        currentEvent.statusByte = track->runningStatus;
    }
    else
    {
        track->cursor += 1;
    }
    currentEvent.messageType = currentEvent.statusByte & MIDI_STATUS_TYPE_MASK;
    currentEvent.channel = currentEvent.statusByte & MIDI_STATUS_CHANNEL_MASK;

    switch (currentEvent.messageType)
    {
    case MIDI_STATUS_SYSTEM_GROUP:
        if (currentEvent.statusByte == MIDI_OPCODE_SYSTEM_EXCLUSIVE)
        {
            if (this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor] != NULL)
            {
                UnprepareHeader(this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor]);
            }

            size_t headerAllocationSize = sizeof(MIDIHDR);
            currentEvent.longMessageHeader = this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor] =
                (LPMIDIHDR)malloc(headerAllocationSize);
            currentEvent.eventDataLength = MidiOutput::SkipVariableLength(&track->cursor);
            memset(currentEvent.longMessageHeader, 0, sizeof(MIDIHDR));
            currentEvent.longMessageHeader->lpData = (LPSTR)malloc(currentEvent.eventDataLength + 1);
            currentEvent.longMessageHeader->lpData[0] = MIDI_OPCODE_SYSTEM_EXCLUSIVE;
            currentEvent.longMessageHeader->dwFlags = 0;
            currentEvent.longMessageHeader->dwBufferLength = currentEvent.eventDataLength + 1;
            for (i = 0; i < currentEvent.eventDataLength; i++)
            {
                currentEvent.longMessageHeader->lpData[i + 1] = *track->cursor;
                track->cursor++;
            }
            if (this->outputDevice.SendLongMsg(currentEvent.longMessageHeader))
            {
                void *longMessageData = currentEvent.longMessageHeader->lpData;
                free(longMessageData);
                free(currentEvent.longMessageHeader);
                this->pendingLongMessageHeaders[this->pendingLongMessageHeaderCursor] = NULL;
            }
            this->pendingLongMessageHeaderCursor += 1;
            this->pendingLongMessageHeaderCursor = this->pendingLongMessageHeaderCursor % 32;
        }
        else if (currentEvent.statusByte == MIDI_FILE_META_EVENT_PREFIX)
        {
            // In a standard MIDI file, 0xff introduces a meta-event.
            // It is not a system reset to send to the MIDI device.
            metaEvent = *track->cursor;
            track->cursor += 1;
            currentEvent.eventDataLength = MidiOutput::SkipVariableLength(&track->cursor);
            // End of Track meta-event.
            if (metaEvent == MIDI_META_END_OF_TRACK)
            {
                track->trackPlaying = 0;
                return;
            }
            // Set Tempo meta-event.
            if (metaEvent == MIDI_META_SET_TEMPO)
            {
                this->elapsedTicksBeforeTempoChange +=
                    (this->elapsedMillisecondsAtCurrentTempo * this->ticksPerQuarterNote * 1000 /
                     this->microsecondsPerQuarterNote);
                this->elapsedMillisecondsAtCurrentTempo = 0;
                this->microsecondsPerQuarterNote = 0;
                for (i = 0; i < currentEvent.eventDataLength; i += 1)
                {
                    this->microsecondsPerQuarterNote +=
                        this->microsecondsPerQuarterNote * 0x100 + *track->cursor;
                    track->cursor += 1;
                }
                bpm = 60000000 / this->microsecondsPerQuarterNote;
                break;
            }
            track->cursor = track->cursor + currentEvent.eventDataLength;
        }
        break;
    case MIDI_OPCODE_NOTE_OFF:
    case MIDI_OPCODE_NOTE_ON:
    case MIDI_OPCODE_POLYPHONIC_AFTERTOUCH:
    case MIDI_OPCODE_CONTROL_CHANGE:
    case MIDI_OPCODE_PITCH_BEND_CHANGE:
        currentEvent.eventData1 = *track->cursor;
        track->cursor += 1;
        dataByte2 = *track->cursor;
        track->cursor += 1;
        break;
    case MIDI_OPCODE_PROGRAM_CHANGE:
    case MIDI_OPCODE_CHANNEL_AFTERTOUCH:
        currentEvent.eventData1 = *track->cursor;
        track->cursor += 1;
        dataByte2 = 0;
        break;
    }
    switch (currentEvent.messageType)
    {
    case MIDI_OPCODE_NOTE_ON:
        if (dataByte2 != 0)
        {
            currentEvent.eventData1 += this->noteTranspose;
            this->channels[currentEvent.channel].keyPressedFlags[currentEvent.eventData1 >> 3] |= (u8)(1 << (currentEvent.eventData1 & 7));
            break;
        }
    case MIDI_OPCODE_NOTE_OFF:
        currentEvent.eventData1 += this->noteTranspose;
        this->channels[currentEvent.channel].keyPressedFlags[currentEvent.eventData1 >> 3] &= (u8)(~(1 << (currentEvent.eventData1 & 7)));
        break;
    case MIDI_OPCODE_PROGRAM_CHANGE:
        // Program Change
        this->channels[currentEvent.channel].instrument = currentEvent.eventData1;
        break;
    case MIDI_OPCODE_CONTROL_CHANGE:
        switch (currentEvent.eventData1)
        {
        case MIDI_CONTROLLER_BANK_SELECT:
            // Bank Select
            this->channels[currentEvent.channel].instrumentBank = dataByte2;
            break;
        case MIDI_CONTROLLER_CHANNEL_VOLUME:
            // Channel Volume
            this->channels[currentEvent.channel].channelVolume = dataByte2;
            currentEvent.adjustedChannelVolume = (f32)dataByte2 * this->fadeOutVolumeMultiplier;
            if (currentEvent.adjustedChannelVolume < 0)
            {
                currentEvent.adjustedChannelVolume = 0;
            }
            else if (0x7f < currentEvent.adjustedChannelVolume)
            {
                currentEvent.adjustedChannelVolume = 0x7f;
            }
            dataByte2 = this->channels[currentEvent.channel].modifiedVolume = currentEvent.adjustedChannelVolume;
            break;
        case MIDI_CONTROLLER_EFFECT_ONE_DEPTH:
            // Effects 1 Depth
            this->channels[currentEvent.channel].effectOneDepth = dataByte2;
            break;
        case MIDI_CONTROLLER_EFFECT_THREE_DEPTH:
            // Effects 3 Depth
            this->channels[currentEvent.channel].effectThreeDepth = dataByte2;
            break;
        case MIDI_CONTROLLER_PAN:
            // Pan
            this->channels[currentEvent.channel].pan = dataByte2;
            break;
        case MIDI_CONTROLLER_LOOP_CHECKPOINT:
            // TH095 uses controller 2 to snapshot every track plus global tempo/time.
            for (loopCheckpointTrack = &this->tracks[0], i = 0;
                 i < this->numTracks;
                 i += 1, loopCheckpointTrack += 1)
            {
                loopCheckpointTrack->loopCursor = loopCheckpointTrack->cursor;
                loopCheckpointTrack->loopNextEventTick = loopCheckpointTrack->nextEventTick;
            }
            this->tempoAtLoopPoint = this->microsecondsPerQuarterNote;
            this->elapsedMillisecondsAtLoopPoint = this->elapsedMillisecondsAtCurrentTempo;
            this->elapsedTicksAtLoopPoint = this->elapsedTicksBeforeTempoChange;
            break;
        case MIDI_CONTROLLER_LOOP_RESTORE:
            // TH095 uses controller 4 to restore the saved loop scheduler state.
            for (resetTrack = &this->tracks[0], i = 0;
                 i < this->numTracks;
                 i += 1, resetTrack += 1)
            {
                resetTrack->cursor = (byte *)resetTrack->loopCursor;
                resetTrack->nextEventTick = resetTrack->loopNextEventTick;
            }
            this->microsecondsPerQuarterNote = this->tempoAtLoopPoint;
            this->elapsedMillisecondsAtCurrentTempo = this->elapsedMillisecondsAtLoopPoint;
            this->elapsedTicksBeforeTempoChange = this->elapsedTicksAtLoopPoint;
        }
        break;
    }
    if (currentEvent.statusByte < MIDI_STATUS_SYSTEM_GROUP)
    {
        this->outputDevice.SendShortMsg(currentEvent.statusByte, currentEvent.eventData1, dataByte2);
    }
    track->runningStatus = currentEvent.statusByte;
    nextEventDeltaTicks = MidiOutput::SkipVariableLength(&track->cursor);
    track->nextEventTick = track->nextEventTick + nextEventDeltaTicks;
}

// FUNCTION: TH095 0x00423310; TH08 Midi.cpp provides fade-loop ancestry.
void MidiOutput::FadeOutSetVolume(i32 volumeOffset)
{
    struct MidiFadeLocals
    {
        i32 fadeVolumeClamped;
        u32 fadeStatusByte;
        u32 fadeVolumeByte;
        i32 fadeChannelIndex;
        i32 fadeControllerNumber;
    } locals;


    if (this->volumeUpdatesSuppressed != 0)
    {
        return;
    }
    locals.fadeControllerNumber = MIDI_CONTROLLER_CHANNEL_VOLUME;
    for (locals.fadeChannelIndex = 0;
         locals.fadeChannelIndex < ARRAY_SIZE_SIGNED(this->channels);
         locals.fadeChannelIndex += 1)
    {
        locals.fadeStatusByte = (u8)(locals.fadeChannelIndex + MIDI_OPCODE_CONTROL_CHANGE);
        locals.fadeVolumeClamped =
            (i32)(this->channels[locals.fadeChannelIndex].channelVolume *
                  this->fadeOutVolumeMultiplier) +
            volumeOffset;
        if (locals.fadeVolumeClamped < 0)
        {
            locals.fadeVolumeClamped = 0;
        }
        else if (locals.fadeVolumeClamped > 127)
        {
            locals.fadeVolumeClamped = 127;
        }
        locals.fadeVolumeByte = (u8)locals.fadeVolumeClamped;
        this->outputDevice.SendShortMsg(
            locals.fadeStatusByte, locals.fadeControllerNumber, locals.fadeVolumeByte);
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
    StartTimerImpl(16, NULL, NULL);
}

// FUNCTION: TH095 0x00423410; TH08 Midi.cpp is the source-shape oracle.
void MidiTimer::StopTimer()
{
    StopTimerImpl();
}

}; // namespace th095
