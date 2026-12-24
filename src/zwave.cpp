#define STRICT

#include <stddef.h>
#include <stdlib.h>

#include "BgmStreamRing.hpp"
#include "SoundPlayer.hpp"
#include "dxutil.hpp"
#include "utils.hpp"
#include "zwave.hpp"

#include <dsound.h>
#include <windows.h>

namespace th095
{

// ZUN extensions to the Microsoft DSUtil sound wrapper. The TH08 source is
// the source-shape oracle; every TH095 address and layout remains target-local.

static const i32 PCM_8BIT_SILENCE = 0x80;
static const i32 PCM_ZERO_SILENCE = 0;
static const HRESULT BGM_REFILL_SKIPPED = CO_E_FIRST;

// VC7.1 folds this constructor with PbgArchiveEntry's at retail 0x00452E50.
// The PbgArchiveEntry unit owns the shared target body.
CSoundManager::CSoundManager()
{
    m_pDS = NULL;
}

// FUNCTION: TH095 0x00452E70.
CSoundManager::~CSoundManager()
{
    SAFE_RELEASE(m_pDS);
}

// FUNCTION: TH095 0x00452EA0.
HRESULT CSoundManager::Initialize(
    HWND window,
    DWORD cooperativeLevel,
    DWORD primaryChannels,
    DWORD primaryFrequency,
    DWORD primaryBitRate)
{
    HRESULT hr;
    LPDIRECTSOUNDBUFFER primary;

    primary = NULL;

    SAFE_RELEASE(m_pDS);
    if (FAILED(hr = DirectSoundCreate8(NULL, &m_pDS, NULL)))
        return hr;
    if (FAILED(hr = m_pDS->SetCooperativeLevel(window, cooperativeLevel)))
        return hr;

    SetPrimaryBufferFormat(
        primaryChannels, primaryFrequency, primaryBitRate);
    return S_OK;
}

// FUNCTION: TH095 0x00452F30.
HRESULT CSoundManager::SetPrimaryBufferFormat(
    DWORD primaryChannels,
    DWORD primaryFrequency,
    DWORD primaryBitRate)
{
    HRESULT hr;
    DSBUFFERDESC description;
    WAVEFORMATEX format;
    LPDIRECTSOUNDBUFFER primary;

    primary = NULL;

    if (m_pDS == NULL)
        return CO_E_NOTINITIALIZED;

    ZeroMemory(&description, sizeof(description));
    description.dwSize = sizeof(description);
    description.dwFlags = DSBCAPS_PRIMARYBUFFER;
    description.dwBufferBytes = 0;
    description.lpwfxFormat = NULL;
    if (FAILED(hr = m_pDS->CreateSoundBuffer(
            &description, &primary, NULL)))
        return hr;

    ZeroMemory(&format, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = (WORD)primaryChannels;
    format.nSamplesPerSec = primaryFrequency;
    format.wBitsPerSample = (WORD)primaryBitRate;
    format.nBlockAlign = format.wBitsPerSample / 8 * format.nChannels;
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    if (FAILED(hr = primary->SetFormat(&format)))
        return hr;

    SAFE_RELEASE(primary);
    return S_OK;
}

// FUNCTION: TH095 0x00453050.
HRESULT CSoundManager::CreateStreaming(
    CStreamingSound **streamingSound,
    LPTSTR filename,
    DWORD creationFlags,
    GUID algorithm,
    DWORD notifyCount,
    DWORD notifySize,
    HANDLE notifyEvent,
    ThBgmFormat *format)
{
    LPDIRECTSOUNDNOTIFY notifier;
    HRESULT hr;
    DSBUFFERDESC description;
    LPDIRECTSOUNDBUFFER sound;
    CWaveFile *file;
    DSBPOSITIONNOTIFY *positions;
    DWORD totalSize;

    if (m_pDS == NULL)
        return CO_E_NOTINITIALIZED;

    sound = NULL;
    file = NULL;
    positions = NULL;
    notifier = NULL;

    file = new CWaveFile();
    if (file->Open(filename, format, WAVEFILE_READ) != S_OK)
    {
        delete file;
        file = NULL;
        return E_FAIL;
    }

    totalSize = notifySize * notifyCount;
    ZeroMemory(&description, sizeof(description));
    description.dwSize = sizeof(description);
    description.dwFlags =
        creationFlags | DSBCAPS_CTRLPOSITIONNOTIFY |
        DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2 |
        DSBCAPS_CTRLVOLUME | DSBCAPS_LOCSOFTWARE;
    description.dwBufferBytes = totalSize;
    description.guid3DAlgorithm = algorithm;
    description.lpwfxFormat = &file->m_pzwf->format;

    if (FAILED(hr = m_pDS->CreateSoundBuffer(
            &description, &sound, NULL)))
        return E_FAIL;
    if (FAILED(hr = sound->QueryInterface(
            IID_IDirectSoundNotify, (VOID **)&notifier)))
        return E_FAIL;

    positions = new DSBPOSITIONNOTIFY[notifyCount];
    if (positions == NULL)
        return E_OUTOFMEMORY;
    for (DWORD i = 0; i < notifyCount; ++i)
    {
        positions[i].dwOffset = notifySize * i + notifySize - 1;
        positions[i].hEventNotify = notifyEvent;
    }

    if (FAILED(hr = notifier->SetNotificationPositions(
            notifyCount, positions)))
    {
        SAFE_RELEASE(notifier);
        SAFE_DELETE(positions);
        return E_FAIL;
    }
    SAFE_RELEASE(notifier);
    SAFE_DELETE(positions);

    *streamingSound =
        new CStreamingSound(sound, totalSize, file, notifySize);
    CopyMemory(
        &(*streamingSound)->m_dsbd,
        &description,
        sizeof(DSBUFFERDESC));
    (*streamingSound)->m_pSoundManager = this;
    (*streamingSound)->m_hNotifyEvent = notifyEvent;
    (*streamingSound)->m_bIsLocked = FALSE;
    return S_OK;
}

// FUNCTION: TH095 0x004533B0.
HRESULT CSoundManager::CreateStreamingFromMemory(
    CStreamingSound **streamingSound,
    BYTE *data,
    ULONG dataSize,
    ThBgmFormat *format,
    DWORD creationFlags,
    GUID algorithm,
    DWORD notifyCount,
    DWORD notifySize,
    HANDLE notifyEvent)
{
    LPDIRECTSOUNDNOTIFY notifier;
    HRESULT hr;
    DSBUFFERDESC description;
    LPDIRECTSOUNDBUFFER sound;
    CWaveFile *file;
    DSBPOSITIONNOTIFY *positions;
    DWORD totalSize;

    utils::DebugPrint("StreamingSound Create \r\n");
    if (m_pDS == NULL)
        return CO_E_NOTINITIALIZED;

    sound = NULL;
    file = NULL;
    positions = NULL;
    notifier = NULL;

    file = new CWaveFile();
    file->OpenFromMemory(data, dataSize, format, 0);

    totalSize = notifySize * notifyCount;
    ZeroMemory(&description, sizeof(description));
    description.dwSize = sizeof(description);
    description.dwFlags =
        creationFlags | DSBCAPS_CTRLPOSITIONNOTIFY |
        DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2 |
        DSBCAPS_CTRLVOLUME | DSBCAPS_LOCSOFTWARE;
    description.dwBufferBytes = totalSize;
    description.guid3DAlgorithm = algorithm;
    description.lpwfxFormat = &file->m_pzwf->format;

    if (FAILED(hr = m_pDS->CreateSoundBuffer(
            &description, &sound, NULL)))
        return E_FAIL;
    if (FAILED(hr = sound->QueryInterface(
            IID_IDirectSoundNotify, (VOID **)&notifier)))
        return E_FAIL;

    positions = new DSBPOSITIONNOTIFY[notifyCount];
    if (positions == NULL)
        return E_OUTOFMEMORY;
    for (DWORD i = 0; i < notifyCount; ++i)
    {
        positions[i].dwOffset = notifySize * i + notifySize - 1;
        positions[i].hEventNotify = notifyEvent;
    }

    if (FAILED(hr = notifier->SetNotificationPositions(
            notifyCount, positions)))
    {
        SAFE_RELEASE(notifier);
        SAFE_DELETE(positions);
        return E_FAIL;
    }
    SAFE_RELEASE(notifier);
    SAFE_DELETE(positions);

    *streamingSound =
        new CStreamingSound(sound, totalSize, file, notifySize);
    CopyMemory(
        &(*streamingSound)->m_dsbd,
        &description,
        sizeof(DSBUFFERDESC));
    (*streamingSound)->m_pSoundManager = this;
    (*streamingSound)->m_hNotifyEvent = notifyEvent;
    (*streamingSound)->m_bIsLocked = FALSE;
    utils::DebugPrint("Success \r\n");
    return S_OK;
}

// FUNCTION: TH095 0x004536E0.
CSound::CSound(
    LPDIRECTSOUNDBUFFER *soundBuffers,
    DWORD bufferSize,
    DWORD bufferCount,
    CWaveFile *waveFile)
{
    DWORD i;

    m_apDSBuffer = new LPDIRECTSOUNDBUFFER[bufferCount];
    for (i = 0; i < bufferCount; ++i)
        m_apDSBuffer[i] = soundBuffers[i];

    m_dwDSBufferSize = bufferSize;
    m_dwNumBuffers = bufferCount;
    m_pWaveFile = waveFile;
    FillBufferWithSound(m_apDSBuffer[0], FALSE);
    for (i = 0; i < bufferCount; ++i)
        m_apDSBuffer[i]->SetCurrentPosition(0);
    m_bIsPlaying = FALSE;
}

// FUNCTION: TH095 0x004537F0.
HRESULT CStreamingSound::InitSoundBuffers()
{
    DWORD j;
    LPDIRECTSOUNDNOTIFY notifier;
    DSBPOSITIONNOTIFY *notifications;
    DWORD i;

    m_bIsPlaying = FALSE;

    for (i = 0; i < m_dwNumBuffers; ++i)
        SAFE_RELEASE(m_apDSBuffer[i]);
    SAFE_DELETE(m_apDSBuffer);

    notifications = NULL;
    notifier = NULL;
    m_apDSBuffer = new LPDIRECTSOUNDBUFFER[m_dwNumBuffers];

    for (i = 0; i < m_dwNumBuffers; ++i)
    {
        if (FAILED(m_pSoundManager->m_pDS->CreateSoundBuffer(
                &m_dsbd, &m_apDSBuffer[i], NULL)))
            return E_FAIL;
        if (FAILED(m_apDSBuffer[i]->QueryInterface(
                IID_IDirectSoundNotify, (VOID **)&notifier)))
            return E_FAIL;

        notifications = new DSBPOSITIONNOTIFY[BGM_STREAM_NOTIFICATION_COUNT];
        if (notifications == NULL)
            return E_OUTOFMEMORY;

        for (j = 0; j < BGM_STREAM_NOTIFICATION_COUNT; ++j)
        {
            notifications[j].dwOffset =
                m_dwNotifySize * j + m_dwNotifySize - 1;
            notifications[j].hEventNotify = m_hNotifyEvent;
        }

        if (FAILED(notifier->SetNotificationPositions(BGM_STREAM_NOTIFICATION_COUNT, notifications)))
        {
            SAFE_RELEASE(notifier);
            SAFE_DELETE(notifications);
            return E_FAIL;
        }
        SAFE_RELEASE(notifier);
        SAFE_DELETE(notifications);
    }
    return S_OK;
}

// FUNCTION: TH095 0x00453A50.
CSound::~CSound()
{
    for (DWORD i = 0; i < m_dwNumBuffers; ++i)
        SAFE_RELEASE(m_apDSBuffer[i]);
    SAFE_DELETE_ARRAY(m_apDSBuffer);
    SAFE_DELETE(m_pWaveFile);
}

// FUNCTION: TH095 0x00453B40.
HRESULT CSound::FillBufferWithSound(
    LPDIRECTSOUNDBUFFER soundBuffer, BOOL repeatIfLarger)
{
    HRESULT hr;
    VOID *lockedBuffer = NULL;
    DWORD lockedSize = 0;
    DWORD waveBytesRead = 0;

    if (soundBuffer == NULL)
        return CO_E_NOTINITIALIZED;
    if (FAILED(hr = RestoreBuffer(soundBuffer, NULL)))
        return hr;
    if (FAILED(hr = soundBuffer->Lock(
            0,
            m_dwDSBufferSize,
            &lockedBuffer,
            &lockedSize,
            NULL,
            NULL,
            0)))
        return hr;

    m_pWaveFile->ResetFile(false);
    if (FAILED(hr = m_pWaveFile->Read(
            (BYTE *)lockedBuffer, lockedSize, &waveBytesRead)))
        return hr;

    if (waveBytesRead == 0)
    {
        FillMemory(
            (BYTE *)lockedBuffer,
            lockedSize,
            (BYTE)(m_pWaveFile->m_pzwf->format.wBitsPerSample == 8 ? PCM_8BIT_SILENCE : PCM_ZERO_SILENCE));
    }
    else if (waveBytesRead < lockedSize)
    {
        if (repeatIfLarger)
        {
            DWORD readSoFar = waveBytesRead;
            while (readSoFar < lockedSize)
            {
                if (FAILED(hr = m_pWaveFile->ResetFile(false)))
                    return hr;
                hr = m_pWaveFile->Read(
                    (BYTE *)lockedBuffer + readSoFar,
                    lockedSize - readSoFar,
                    &waveBytesRead);
                if (FAILED(hr))
                    return hr;
                readSoFar += waveBytesRead;
            }
        }
        else
        {
            FillMemory(
                (BYTE *)lockedBuffer + waveBytesRead,
                lockedSize - waveBytesRead,
                (BYTE)(
                    m_pWaveFile->m_pzwf->format.wBitsPerSample == 8 ? PCM_8BIT_SILENCE : PCM_ZERO_SILENCE));
        }
    }

    soundBuffer->Unlock(lockedBuffer, lockedSize, NULL, 0);
    return S_OK;
}

// FUNCTION: TH095 0x00453D30.
HRESULT CSound::RestoreBuffer(
    LPDIRECTSOUNDBUFFER soundBuffer, BOOL *wasRestored)
{
    HRESULT hr;

    if (soundBuffer == NULL)
        return CO_E_NOTINITIALIZED;
    if (wasRestored != NULL)
        *wasRestored = FALSE;

    DWORD status;
    if (FAILED(hr = soundBuffer->GetStatus(&status)))
        return hr;
    if (status & DSBSTATUS_BUFFERLOST)
    {
        do
        {
            hr = soundBuffer->Restore();
            if (hr == DSERR_BUFFERLOST)
                Sleep(10);
        } while (hr = soundBuffer->Restore());

        if (wasRestored != NULL)
            *wasRestored = TRUE;
        return S_OK;
    }
    return S_FALSE;
}

// FUNCTION: TH095 0x00453DE0.
LPDIRECTSOUNDBUFFER CSound::GetFreeBuffer()
{
    BOOL isPlaying = FALSE;

    if (m_apDSBuffer == NULL)
        return FALSE;
    DWORD bufferIndex;
    for (bufferIndex = 0; bufferIndex < m_dwNumBuffers; ++bufferIndex)
    {
        if (m_apDSBuffer[bufferIndex] != NULL)
        {
            DWORD status = 0;
            m_apDSBuffer[bufferIndex]->GetStatus(&status);
            if ((status & DSBSTATUS_PLAYING) == 0)
                break;
        }
    }

    if (bufferIndex != m_dwNumBuffers)
        return m_apDSBuffer[bufferIndex];
    return m_apDSBuffer[rand() % m_dwNumBuffers];
}

// FUNCTION: TH095 0x00453EA0.
LPDIRECTSOUNDBUFFER CSound::GetBuffer(DWORD index)
{
    if (m_apDSBuffer == NULL)
        return NULL;
    if (index >= m_dwNumBuffers)
        return NULL;
    return m_apDSBuffer[index];
}

// FUNCTION: TH095 0x00453EE0.
HRESULT CSound::Play(DWORD priority, DWORD flags)
{
    HRESULT hr;
    BOOL wasRestored;
    LPDIRECTSOUNDBUFFER soundBuffer;

    if (m_apDSBuffer == NULL)
        return CO_E_NOTINITIALIZED;
    soundBuffer = GetFreeBuffer();
    if (soundBuffer == NULL)
        return E_FAIL;
    if (FAILED(hr = RestoreBuffer(soundBuffer, &wasRestored)))
        return hr;
    if (wasRestored)
    {
        if (FAILED(hr = FillBufferWithSound(soundBuffer, FALSE)))
            return hr;
        Reset();
    }

    m_iFadeType = SOUND_FADE_NONE;
    m_iCurFadeProgress = 0;
    m_iTotalFade = 0;
    SetVolume(0);
    m_bIsPlaying = TRUE;
    m_dwPriority = priority;
    m_dwFlags = flags;
    unconsumedDword2C = 0;
    return soundBuffer->Play(0, priority, flags);
}

// FUNCTION: TH095 0x00453FD0.
HRESULT CSound::SetVolume(i32 volume)
{
    f32 volumeScale = g_SoundPlayer.bgmVolume / 100.0f;

    if (g_SoundPlayer.bgmVolume != 0)
    {
        volumeScale = 1.0f - volumeScale;
        volumeScale = volumeScale * volumeScale;
        volumeScale = 1.0f - volumeScale;
        return m_apDSBuffer[0]->SetVolume(
            (i32)((volume + 5000) * volumeScale) - 5000);
    }
    return m_apDSBuffer[0]->SetVolume(DSBVOLUME_MIN);
}

// FUNCTION: TH095 0x00454070.
HRESULT CSound::Stop()
{
    if (m_apDSBuffer == NULL)
        return CO_E_NOTINITIALIZED;

    HRESULT hr = 0;
    m_bIsPlaying = FALSE;
    for (DWORD i = 0; i < m_dwNumBuffers; ++i)
    {
        hr |= m_apDSBuffer[i]->Stop();
        hr |= m_apDSBuffer[i]->SetCurrentPosition(0);
    }
    m_iFadeType = SOUND_FADE_NONE;
    return hr;
}

// FUNCTION: TH095 0x00454120.
HRESULT CSound::Pause()
{
    if (m_apDSBuffer == NULL)
        return CO_E_NOTINITIALIZED;

    HRESULT hr = 0;
    m_bIsPlaying = FALSE;
    hr |= m_apDSBuffer[0]->Stop();
    return hr;
}

// FUNCTION: TH095 0x00454170.
HRESULT CSound::Unpause()
{
    if (m_apDSBuffer == NULL)
        return CO_E_NOTINITIALIZED;

    LPDIRECTSOUNDBUFFER buffer = m_apDSBuffer[0];
    m_bIsPlaying = TRUE;
    return buffer->Play(0, m_dwPriority, m_dwFlags);
}

// FUNCTION: TH095 0x004541C0.
HRESULT CSound::Reset()
{
    if (m_apDSBuffer == NULL)
        return CO_E_NOTINITIALIZED;

    HRESULT hr = 0;
    for (DWORD i = 0; i < m_dwNumBuffers; ++i)
        hr |= m_apDSBuffer[i]->SetCurrentPosition(0);
    return hr;
}

// FUNCTION: TH095 0x00454230.
CStreamingSound::CStreamingSound(
    LPDIRECTSOUNDBUFFER buffer,
    DWORD bufferSize,
    CWaveFile *waveFile,
    DWORD notifySize)
    : CSound(&buffer, bufferSize, 1, waveFile)
{
    m_dwLastPlayPos = 0;
    m_dwPlayProgress = 0;
    m_dwNotifySize = notifySize;
    m_dwNextWriteOffset = 0;
    m_bFillNextNotificationWithSilence = FALSE;
}

// FUNCTION: TH095 0x004542C0. The compiler emits the scalar deleting
// destructor at 0x00454290 from this virtual destructor definition.
CStreamingSound::~CStreamingSound()
{
}

// FUNCTION: TH095 0x004542E0.
HRESULT CStreamingSound::UpdateFadeOut()
{
    if (m_iFadeType == SOUND_FADE_OUT)
    {
        if (--m_iCurFadeProgress <= 0)
        {
            m_iFadeType = SOUND_FADE_NONE;
            m_apDSBuffer[0]->Stop();
            return S_FALSE;
        }
        i32 newVolume = m_iCurFadeProgress * 5000 / m_iTotalFade - 5000;
        HRESULT hr = SetVolume(newVolume);
    }
    return S_OK;
}

// FUNCTION: TH095 0x00454370.
HRESULT CStreamingSound::UpdateFadeIn()
{
    if (m_iFadeType == SOUND_FADE_IN)
    {
        if (--m_iCurFadeProgress <= 0)
        {
            m_iFadeType = SOUND_FADE_NONE;
            return S_FALSE;
        }
        i32 newVolume = 0 - m_iCurFadeProgress * 5000 / m_iTotalFade;
        HRESULT hr = SetVolume(newVolume);
    }
    return S_OK;
}

// FUNCTION: TH095 0x00454450.
HRESULT CStreamingSound::UpdatePartialFadeOut()
{
    if (m_iFadeType == SOUND_FADE_PARTIAL_OUT)
    {
        if (--m_iCurFadeProgress <= 0)
        {
            m_iFadeType = SOUND_FADE_NONE;
            return S_FALSE;
        }
        i32 newVolume = m_iCurFadeProgress * 1000 / m_iTotalFade - 1000;
        HRESULT hr = SetVolume(newVolume);
    }
    return S_OK;
}

// FUNCTION: TH095 0x004543E0.
HRESULT CStreamingSound::UpdatePartialFadeIn()
{
    if (m_iFadeType == SOUND_FADE_PARTIAL_IN)
    {
        if (--m_iCurFadeProgress <= 0)
        {
            m_iFadeType = SOUND_FADE_NONE;
            return S_FALSE;
        }
        i32 newVolume = 0 - m_iCurFadeProgress * 1000 / m_iTotalFade;
        HRESULT hr = SetVolume(newVolume);
    }
    return S_OK;
}

// FUNCTION: TH095 0x004544C0.
HRESULT CStreamingSound::HandleWaveStreamNotification(BOOL looped)
{
    DWORD bytesRead;
    DWORD write;
    DWORD currentPlayPosition;
    DWORD firstSize;
    HRESULT result;
    DWORD delta;
    BOOL restored;
    VOID *secondData;
    DWORD play;
    DWORD written;
    VOID *region;
    DWORD secondSize;

    if (m_apDSBuffer == NULL || m_pWaveFile == NULL)
        return CO_E_NOTINITIALIZED;

    m_apDSBuffer[0]->GetCurrentPosition(&play, &write);
    // The subtraction is unsigned. The target's second arm cannot reject a
    // write at the end of the ring when the DirectSound cursor wraps to zero.
    if ((m_dwNextWriteOffset >= write - m_dwNotifySize &&
         m_dwNextWriteOffset < write) ||
        (write - m_dwNotifySize < 0 &&
         m_dwNextWriteOffset >= m_dwDSBufferSize - m_dwNotifySize))
    {
        utils::DebugPrint("Stream Skip\n");
        return BGM_REFILL_SKIPPED;
    }

    if (FAILED(result = RestoreBuffer(m_apDSBuffer[0], &restored)))
    {
        utils::DebugPrint(
            "error : RestoreBuffer in HandleWaveStreamNotification\r\n");
        return result;
    }
    if (restored)
    {
        if (FAILED(result = FillBufferWithSound(m_apDSBuffer[0], FALSE)))
        {
            utils::DebugPrint(
                "error : FillBufferWithSound in HandleWaveStreamNotification\r\n");
            return result;
        }
        return S_OK;
    }

    region = NULL;
    secondData = NULL;
    if (FAILED(result = m_apDSBuffer[0]->Lock(
            m_dwNextWriteOffset,
            m_dwNotifySize,
            &region,
            &firstSize,
            &secondData,
            &secondSize,
            0)))
    {
        utils::DebugPrint(
            "error : Buffer->Lock in HandleWaveStreamNotification\r\n");
        return result;
    }
    if (secondData != NULL)
        return E_UNEXPECTED;

    if (!m_bFillNextNotificationWithSilence)
    {
        if (FAILED(result = m_pWaveFile->Read(
                (BYTE *)region, firstSize, &written)))
        {
            utils::DebugPrint(
                "error : m_pWaveFile->Read in HandleWaveStreamNotification\r\n");
            return result;
        }
    }
    else
    {
        FillMemory(
            region,
            firstSize,
            (BYTE)(m_pWaveFile->m_pzwf->format.wBitsPerSample == 8 ? PCM_8BIT_SILENCE : PCM_ZERO_SILENCE));
        written = firstSize;
    }

    if (written < firstSize)
    {
        if (!looped)
        {
            FillMemory(
                (BYTE *)region + written,
                firstSize - written,
                (BYTE)(m_pWaveFile->m_pzwf->format.wBitsPerSample == 8 ? PCM_8BIT_SILENCE : PCM_ZERO_SILENCE));
            m_bFillNextNotificationWithSilence = TRUE;
        }
        else
        {
            bytesRead = written;
            while (bytesRead < firstSize)
            {
                if (FAILED(result = m_pWaveFile->ResetFile(true)))
                {
                    utils::DebugPrint(
                        "error : m_pWaveFile->ResetFile in HandleWaveStreamNotification\r\n");
                    return result;
                }
                if (FAILED(result = m_pWaveFile->Read(
                        (BYTE *)region + bytesRead,
                        firstSize - bytesRead,
                        &written)))
                {
                    utils::DebugPrint(
                        "error : m_pWaveFile->Read(+) in HandleWaveStreamNotification\r\n");
                    return result;
                }
                bytesRead += written;
            }
        }
    }

    m_apDSBuffer[0]->Unlock(region, firstSize, NULL, 0);
    if (FAILED(result = m_apDSBuffer[0]->GetCurrentPosition(
            &currentPlayPosition, NULL)))
    {
        utils::DebugPrint(
            "error : m_apDSBuffer[0]->GetCurrentPosition in HandleWaveStreamNotification\r\n");
        return result;
    }

    if (currentPlayPosition < m_dwLastPlayPos)
        delta =
            m_dwDSBufferSize - m_dwLastPlayPos + currentPlayPosition;
    else
        delta = currentPlayPosition - m_dwLastPlayPos;
    m_dwPlayProgress += delta;
    m_dwLastPlayPos = currentPlayPosition;

    if (m_bFillNextNotificationWithSilence &&
        m_dwPlayProgress >= m_pWaveFile->GetSize())
        m_apDSBuffer[0]->Stop();

    m_dwNextWriteOffset += firstSize;
    m_dwNextWriteOffset %= m_dwDSBufferSize;
    return S_OK;
}

// FUNCTION: TH095 0x004548B0.
HRESULT CStreamingSound::Reset()
{
    HRESULT hr;
    BOOL wasRestored;

    if (m_apDSBuffer[0] == NULL || m_pWaveFile == NULL)
        return CO_E_NOTINITIALIZED;

    m_dwLastPlayPos = 0;
    m_dwPlayProgress = 0;
    m_dwNextWriteOffset = 0;
    m_bFillNextNotificationWithSilence = FALSE;

    if (FAILED(hr = RestoreBuffer(m_apDSBuffer[0], &wasRestored)))
        return hr;
    if (wasRestored)
    {
        if (FAILED(hr = FillBufferWithSound(m_apDSBuffer[0], FALSE)))
            return hr;
    }

    m_pWaveFile->ResetFile(false);
    return m_apDSBuffer[0]->SetCurrentPosition(0);
}

// FUNCTION: TH095 0x00454980.
CWaveFile::CWaveFile()
{
    m_pzwf = NULL;
    m_hmmio = NULL;
    m_dwSize = 0;
    m_bIsReadingFromMemory = FALSE;
}

// FUNCTION: TH095 0x004549C0.
CWaveFile::~CWaveFile()
{
    Close();
}

// FUNCTION: TH095 0x004549E0.
HRESULT CWaveFile::Open(
    LPTSTR filename, ThBgmFormat *format, DWORD flags)
{
    m_dwFlags = flags;
    m_bIsReadingFromMemory = FALSE;
    if (m_dwFlags == WAVEFILE_READ)
    {
        if (filename == NULL)
            return E_INVALIDARG;
        utils::DebugPrint("Streaming File Open %s\r\n", filename);
        m_hWaveFile = CreateFileA(
            filename,
            GENERIC_READ,
            FILE_SHARE_READ,
            NULL,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
            NULL);
        if (m_hWaveFile == INVALID_HANDLE_VALUE)
            return E_FAIL;
        m_pzwf = format;
        ResetFile(false);
        m_dwSize = m_ck.cksize;
    }
    return S_OK;
}

// FUNCTION: TH095 0x00454A90.
HRESULT CWaveFile::Reopen(ThBgmFormat *format)
{
    if (m_bIsReadingFromMemory)
        return E_FAIL;
    if (m_hWaveFile == INVALID_HANDLE_VALUE)
        return E_FAIL;
    m_pzwf = format;
    ResetFile(false);
    m_dwSize = m_ck.cksize;
    return S_OK;
}

// FUNCTION: TH095 0x00454AF0.
HRESULT CWaveFile::OpenFromMemory(
    BYTE *data,
    ULONG dataSize,
    ThBgmFormat *format,
    DWORD flags)
{
    m_pzwf = format;
    m_ulDataSize = dataSize;
    m_pbData = data;
    m_pbDataCur = m_pbData;
    m_bIsReadingFromMemory = TRUE;
    if (flags != WAVEFILE_READ)
        return E_NOTIMPL;
    return S_OK;
}

// FUNCTION: TH095 0x00454B50.
DWORD CWaveFile::GetSize()
{
    return m_dwSize;
}

// FUNCTION: TH095 0x00454B70.
HRESULT CWaveFile::ResetFile(bool loop)
{
    DWORD seekResult;
    if (m_bIsReadingFromMemory)
    {
        m_pbDataCur = m_pbData;
        if (m_pzwf->totalLength > 0)
            m_ulDataSize = m_pzwf->totalLength;
        if (loop && m_pzwf->introLength > 0)
            m_pbDataCur += m_pzwf->introLength;
    }
    else
    {
        if (m_hWaveFile == NULL)
            return CO_E_NOTINITIALIZED;
        if (loop && m_pzwf->introLength > 0)
        {
            seekResult = SetFilePointer(
                m_hWaveFile,
                g_SoundPlayer.bgmFileBaseOffset +
                    m_pzwf->introLength + m_pzwf->startOffset,
                NULL,
                FILE_BEGIN);
            m_ck.cksize = m_pzwf->totalLength - m_pzwf->introLength;
        }
        else
        {
            seekResult = SetFilePointer(
                m_hWaveFile,
                g_SoundPlayer.bgmFileBaseOffset + m_pzwf->startOffset,
                NULL,
                FILE_BEGIN);
            m_ck.cksize = m_pzwf->totalLength;
        }
    }
    return S_OK;
}

// FUNCTION: TH095 0x00454CC0.
HRESULT CWaveFile::Read(
    BYTE *buffer,
    DWORD bytesToRead,
    DWORD *bytesRead)
{
    if (m_bIsReadingFromMemory)
    {
        if (m_pbDataCur == NULL)
            return CO_E_NOTINITIALIZED;
        if (bytesRead != NULL)
            *bytesRead = 0;
        if (m_pbDataCur + bytesToRead > m_pbData + m_ulDataSize)
            bytesToRead = m_ulDataSize - (DWORD)(m_pbDataCur - m_pbData);
        CopyMemory(buffer, m_pbDataCur, bytesToRead);
        m_pbDataCur += bytesToRead;
        if (bytesRead != NULL)
            *bytesRead = bytesToRead;
        return S_OK;
    }

    if (m_hWaveFile == NULL)
        return CO_E_NOTINITIALIZED;
    if (buffer == NULL || bytesRead == NULL)
        return E_INVALIDARG;

    UINT bytesIn = bytesToRead;
    if (bytesIn > m_ck.cksize)
        bytesIn = m_ck.cksize;
    m_ck.cksize -= bytesIn;

    DWORD size;
    ReadFile(m_hWaveFile, buffer, bytesIn, &size, NULL);
    if (bytesRead != NULL)
        *bytesRead = size;
    return S_OK;
}

// FUNCTION: TH095 0x00454E10.
HRESULT CWaveFile::Close()
{
    if (m_dwFlags == WAVEFILE_READ)
    {
        CloseHandle(m_hWaveFile);
        m_hWaveFile = INVALID_HANDLE_VALUE;
    }
    return S_OK;
}

} // namespace th095
