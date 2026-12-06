// MIT License
//
// Copyright (c) 2025 Artem Shpynov
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "Logging/LogManager.hpp"
#include "VideoPlayer.hpp"
#include "App/Constants.hpp"
#include "Tools/Unicode.hpp"

#include <filesystem>
#include <algorithm>
#include <string>
#include <shlwapi.h>
#include <iostream>

#pragma comment(lib, "mf.lib")
#pragma comment(lib, "mfplay.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "shlwapi.lib")

namespace AnyFSE::App::Window
{
    Logger log = LogManager::GetLogger("VideoPlayer");

    static const char *MediaEventName(MFP_EVENT_TYPE type)
    {
        switch (type)
        {
        case MFP_EVENT_TYPE_MEDIAITEM_CREATED: return "MEDIAITEM_CREATED";
        case MFP_EVENT_TYPE_MEDIAITEM_SET: return "MEDIAITEM_SET";
        case MFP_EVENT_TYPE_MEDIAITEM_CLEARED: return "MEDIAITEM_CLEARED";
        case MFP_EVENT_TYPE_PLAY: return "PLAY";
        case MFP_EVENT_TYPE_PAUSE: return "PAUSE";
        case MFP_EVENT_TYPE_STOP: return "STOP";
        case MFP_EVENT_TYPE_PLAYBACK_ENDED: return "PLAYBACK_ENDED";
        case MFP_EVENT_TYPE_ERROR: return "ERROR";
        default: return "OTHER";
        }
    }

    LRESULT CALLBACK SimpleVideoPlayer::VideoWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto player = reinterpret_cast<SimpleVideoPlayer*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if (message == WM_NCCREATE)
        {
            auto create = reinterpret_cast<CREATESTRUCT*>(lParam);
            player = static_cast<SimpleVideoPlayer*>(create->lpCreateParams);
            SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(player));
        }
        if (player)
        {
            switch (message)
            {
            case WM_ERASEBKGND:
                return 1;
            case WM_PAINT:
                {
                    PAINTSTRUCT ps;
                    HDC hdc = BeginPaint(hwnd, &ps);
                    player->PaintVideo(hwnd, hdc, false);
                    EndPaint(hwnd, &ps);
                }
                return 0;
            case WM_PRINTCLIENT:
                player->OnPrintClient(hwnd, reinterpret_cast<HDC>(wParam));
                return 0;
            case WM_SIZE:
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            case WM_NCDESTROY:
                SetWindowLongPtr(hwnd, GWLP_USERDATA, 0);
                break;
            }
        }
        return DefWindowProc(hwnd, message, wParam, lParam);
    }

    void SimpleVideoPlayer::OnPrintClient(HWND hwnd, HDC hdc)
    {
        PaintVideo(hwnd, hdc, true);
    }

    void SimpleVideoPlayer::PaintVideo(HWND hwnd, HDC hdc, bool printClient)
    {
        // MFPlay presents video frames itself. Do not request a repaint at EOS through UpdateVideo.
        if (!printClient)
        {
            if (!TryEnterCriticalSection(&m_cs))
                return;
            const bool hasPlayer = m_pPlayer && m_bInitialized;
            LeaveCriticalSection(&m_cs);
            if (hasPlayer)
                return;
        }

        RECT rect;
        GetClientRect(hwnd, &rect);
        COLORREF previousColor = SetDCBrushColor(hdc, m_backgroundColor);
        FillRect(hdc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SetDCBrushColor(hdc, previousColor);
        if (printClient && IsWindowVisible(hwnd))
        {
            // UpdateVideo targets the HWND, not the print DC. Copy the displayed surface when available.
            HDC source = GetDC(hwnd);
            if (source)
            {
                BitBlt(hdc, 0, 0, rect.right, rect.bottom, source, 0, 0, SRCCOPY);
                ReleaseDC(hwnd, source);
            }
        }
    }

    // IUnknown methods
    HRESULT SimpleVideoPlayer::QueryInterface(REFIID riid, void **ppv)
    {
        if (ppv == nullptr)
            return E_POINTER;

        if (riid == IID_IUnknown || riid == __uuidof(IMFPMediaPlayerCallback))
        {
            *ppv = static_cast<IMFPMediaPlayerCallback *>(this);
            AddRef();
            return S_OK;
        }

        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG SimpleVideoPlayer::AddRef()
    {
        return InterlockedIncrement(&m_refCount);
    }

    ULONG SimpleVideoPlayer::Release()
    {
        ULONG refCount = InterlockedDecrement(&m_refCount);
        if (refCount == 0)
        {
            delete this;
        }
        return refCount;
    }

    // IMFPMediaPlayerCallback methods
    void SimpleVideoPlayer::OnMediaPlayerEvent(MFP_EVENT_HEADER *pEventHeader)
    {
        log.Trace("Media event received: name=%s type=%d hr=0x%08lx state=%d thread=%lu callback=%p player=%p",
            MediaEventName(pEventHeader->eEventType), static_cast<int>(pEventHeader->eEventType),
            static_cast<unsigned long>(pEventHeader->hrEvent), static_cast<int>(pEventHeader->eState), GetCurrentThreadId(),
            static_cast<void *>(this), static_cast<void *>(pEventHeader->pMediaPlayer));
        CriticalSectionLock lock(&m_cs);

        log.Trace("Media event locked: player=%p initialized=%d desired=%d waitForEnd=%d playCount=%d",
            static_cast<void *>(m_pPlayer), m_bInitialized, static_cast<int>(m_desiredState), m_waitForEnd, m_playCount);

        // Ignore queued notifications from a player that has already been closed or replaced.
        if (pEventHeader->pMediaPlayer != m_pPlayer || !m_bInitialized)
        {
            log.Trace("Media event ignored: playerMismatch=%d notInitialized=%d",
                pEventHeader->pMediaPlayer != m_pPlayer, !m_bInitialized);
            return;
        }
        if (FAILED(pEventHeader->hrEvent))
        {
            log.Error("Video event failed: 0x%08x", pEventHeader->hrEvent);
            m_waitForEnd = false;
            ShowVideo(false);
            return;
        }

        switch (pEventHeader->eEventType)
        {
            case MFP_EVENT_TYPE_MEDIAITEM_CREATED:
            {
                MFP_MEDIAITEM_CREATED_EVENT* pEvent = (MFP_MEDIAITEM_CREATED_EVENT*)pEventHeader;
                log.Trace("MEDIAITEM_CREATED: item=%p", static_cast<void *>(pEvent->pMediaItem));
                if (pEventHeader->pMediaPlayer && pEvent->pMediaItem)
                {
                    log.Trace("SetMediaItem begin");
                    HRESULT hr = pEventHeader->pMediaPlayer->SetMediaItem(pEvent->pMediaItem);
                    log.Trace("SetMediaItem returned: hr=0x%08lx", static_cast<unsigned long>(hr));
                    if (FAILED(hr))
                    {
                        m_waitForEnd = false;
                        log.Error(log.APIError(), "Cant set media data:");
                    }
                }
            }
            break;
            case MFP_EVENT_TYPE_MEDIAITEM_SET:
            {
                log.Debug("Video is loaded and ready to play");
                SIZE screenSize = {}, videoSize = {};
                log.Trace("GetIdealVideoSize begin");
                HRESULT idealResult = m_pPlayer->GetIdealVideoSize(nullptr, &screenSize);
                log.Trace("GetIdealVideoSize returned: hr=0x%08lx size=%ldx%ld",
                    static_cast<unsigned long>(idealResult), screenSize.cx, screenSize.cy);
                log.Trace("GetNativeVideoSize begin");
                HRESULT nativeResult = m_pPlayer->GetNativeVideoSize(&videoSize, nullptr);
                log.Trace("GetNativeVideoSize returned: hr=0x%08lx size=%ldx%ld",
                    static_cast<unsigned long>(nativeResult), videoSize.cx, videoSize.cy);
                if (FAILED(idealResult) || FAILED(nativeResult) || screenSize.cx <= 0 || screenSize.cy <= 0
                    || videoSize.cx <= 0 || videoSize.cy <= 0)
                {
                    log.Trace("MEDIAITEM_SET: stop waiting because video dimensions are unavailable");
                    m_waitForEnd = false;
                    ShowVideo(false);
                    return;
                }

                float zx = (float)screenSize.cx / videoSize.cx;
                float zy = (float)screenSize.cy / videoSize.cy;
                float zm = max(zx, zy);
                zx = (1.0f - zx / zm) / 2;
                zy = (1.0f - zy / zm) / 2;

                MFVideoNormalizedRect rect;
                rect.left = zx;
                rect.top = zy;
                rect.right = 1.0f - zx;
                rect.bottom = 1.0f - zy;

                log.Trace("SetVideoSourceRect begin");
                const HRESULT sourceRectResult = pEventHeader->pMediaPlayer->SetVideoSourceRect(&rect);
                log.Trace("SetVideoSourceRect returned: hr=0x%08lx", static_cast<unsigned long>(sourceRectResult));
                log.Debug("Video margins applied: %f, %f", zx,zy);

                m_duration = GetDuration(pEventHeader->pMediaPlayer);
                log.Debug("Video duration: %.3f s", (float)m_duration/1000);

                if (m_desiredState == MFP_MEDIAPLAYER_STATE_PLAYING)
                {
                    log.Trace("MEDIAITEM_SET: Play begin");
                    const HRESULT playResult = pEventHeader->pMediaPlayer->Play();
                    log.Trace("MEDIAITEM_SET: Play returned: hr=0x%08lx", static_cast<unsigned long>(playResult));
                    if (FAILED(playResult))
                    {
                        m_waitForEnd = false;
                        return;
                    }
                    log.Debug("Show in MFP_EVENT_TYPE_MEDIAITEM_SET");
                    ShowVideo(true);
                }
            }
            break;
            case MFP_EVENT_TYPE_PLAYBACK_ENDED:
            {
                log.Debug("Video Completed");
                m_waitForEnd = false;
                m_playCount++;
                // Media callbacks run on the owning UI thread; release splash activation before hiding the video.
                OnPlaybackEnded.Notify();
                if (m_loop)
                {
                    log.Debug("Video Loop");
                    pEventHeader->pMediaPlayer->Play();
                }
                else if (m_startLoop != 0)
                {
                    log.Debug("Rewind to %dms", m_startLoop);
                    pEventHeader->pMediaPlayer->SetMute(m_mutedLoop);
                    Rewind(pEventHeader->pMediaPlayer, m_startLoop);
                }
                else if (!m_pause)
                {
                    Close();
                }
            }
            break;
            case MFP_EVENT_TYPE_STOP:
            {
                log.Debug("Video Stopped");
                m_waitForEnd = false;
                if (m_desiredState == MFP_MEDIAPLAYER_STATE_EMPTY)
                {
                    log.Debug("Clearing Media item");
                    pEventHeader->pMediaPlayer->ClearMediaItem();
                }
            }
            break;
            default:
                break;
        }
    }

    SimpleVideoPlayer::SimpleVideoPlayer(COLORREF backgroundColor)
        : m_pPlayer(nullptr)
        , m_refCount(1)
        , m_hwndVideo(nullptr)
        , m_backgroundColor(backgroundColor)
        , m_bInitialized(FALSE)
        , m_loop(false)
        , m_pause(true)
        , m_mutedLoop(false)
        , m_duration(0)
        , m_endLoop(0)
        , m_startLoop(0)
        , m_playCount(0)
        , m_desiredState(MFP_MEDIAPLAYER_STATE_EMPTY)
    {
        const HRESULT comResult = CoInitializeEx(NULL, COINIT_MULTITHREADED);
        log.Trace("Video player constructed: callback=%p thread=%lu CoInitializeEx hr=0x%08lx",
            static_cast<void *>(this), GetCurrentThreadId(), static_cast<unsigned long>(comResult));
        InitializeCriticalSection(&m_cs);
    }

    SimpleVideoPlayer::~SimpleVideoPlayer()
    {
        {
            CriticalSectionLock lock(&m_cs);
            Close();
            if (m_pPlayer)
            {
                log.Debug("Cleanup player");
                HRESULT hr = m_pPlayer->Stop();

                hr = m_pPlayer->Shutdown();
                if (FAILED(hr))
                {
                    log.Error(log.APIError(), "Cant Shutdown player");
                }

                m_pPlayer->Release();
                m_pPlayer = nullptr;
                DestroyWindow(m_hwndVideo);
                m_hwndVideo = nullptr;
            }

            MFShutdown();
            m_bInitialized = FALSE;
        }
        DeleteCriticalSection(&m_cs);
        CoUninitialize();
    }

    int SimpleVideoPlayer::GetPlayCount()
    {
        CriticalSectionLock lock(&m_cs);
        return m_playCount;
    }

    bool SimpleVideoPlayer::ShouldWaitForEnd()
    {
        CriticalSectionLock lock(&m_cs);
        return m_bInitialized && m_waitForEnd && m_playCount == 0 && m_desiredState == MFP_MEDIAPLAYER_STATE_PLAYING;
    }

    HRESULT SimpleVideoPlayer::Load(const WCHAR *videoFile, bool mute, bool loop, bool pause, HWND hwndParent)
    {
        CriticalSectionLock lock(&m_cs);

        log.Trace("Load: thread=%lu callback=%p player=%p initialized=%d mute=%d loop=%d pause=%d parent=%p path=%ls",
            GetCurrentThreadId(), static_cast<void *>(this), static_cast<void *>(m_pPlayer), m_bInitialized,
            mute, loop, pause, static_cast<void *>(hwndParent), videoFile ? videoFile : L"");

        if (m_bInitialized && videoFile && videoFile[0] && m_loadedVideo == videoFile)
        {
            log.Trace("Load reused existing request: desired=%d waitForEnd=%d playCount=%d",
                static_cast<int>(m_desiredState), m_waitForEnd, m_playCount);
            log.Debug("Video: %ls is preloaded already", videoFile);
            return S_OK;
        }

        m_playCount = 0;
        m_waitForEnd = false;

        log.Debug("Load Video: %ls", videoFile ? videoFile : L"");

        if (m_bInitialized)
        {
            log.Debug("Close old");
            Close();
        }

        if (!videoFile || !videoFile[0])
        {
            return S_OK;
        }

        m_loop = loop;
        m_pause = pause;

        ParseLoopTimings(videoFile);

        HRESULT hr = S_OK;

        if (!m_pPlayer)
        {
            log.Trace("MFStartup begin");
            hr = MFStartup(MF_VERSION);
            log.Trace("MFStartup returned: hr=0x%08lx", static_cast<unsigned long>(hr));
            if (FAILED(hr))
                return hr;

            log.Trace("Creating Media Player");

            RECT parentRect;
            GetClientRect(hwndParent, &parentRect);


            WNDCLASSW wc = {};
            wc.lpfnWndProc = VideoWndProc;
            wc.hInstance = GetModuleHandle(NULL);
            wc.lpszClassName = Constants::VideoWindowClass;
            if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
                return HRESULT_FROM_WIN32(GetLastError());

            m_hwndVideo = CreateWindowExW(
                0,
                Constants::VideoWindowClass,
                L"",
                WS_CHILD | WS_CLIPCHILDREN,
                0, 0,
                parentRect.right, parentRect.bottom,
                hwndParent,
                NULL,
                GetModuleHandle(NULL),
                this);

            if (!m_hwndVideo)
                return HRESULT_FROM_WIN32(GetLastError());

            log.Trace("MFPCreateMediaPlayer begin: thread=%lu options=0 window=%p", GetCurrentThreadId(), static_cast<void *>(m_hwndVideo));
            hr = MFPCreateMediaPlayer(
                NULL,
                FALSE,
                0, // Deliver callbacks on this UI thread, which owns the video window and runs the message loop.
                this,
                m_hwndVideo,
                &m_pPlayer);
            log.Trace("MFPCreateMediaPlayer returned: hr=0x%08lx player=%p", static_cast<unsigned long>(hr), static_cast<void *>(m_pPlayer));

            if (FAILED(hr))
            {
                log.Error(log.APIError(), "Creating Media Player Failed");
                DestroyWindow(m_hwndVideo);
                m_hwndVideo = nullptr;
                return hr;
            }

            if (m_pPlayer)
            {
                m_pPlayer->SetMute(mute);
                m_pPlayer->SetBorderColor(m_backgroundColor);
            }

            m_bInitialized = TRUE;
            log.Trace("Media player initialized: player=%p", static_cast<void *>(m_pPlayer));
        }
        ShowVideo(false);

        log.Trace("CreateMediaItemFromURL begin: async=1 path=%ls", videoFile);
        hr = m_pPlayer->CreateMediaItemFromURL(videoFile, FALSE, 0, NULL);
        m_waitForEnd = SUCCEEDED(hr);
        log.Trace("CreateMediaItemFromURL returned: hr=0x%08lx waitForEnd=%d", static_cast<unsigned long>(hr), m_waitForEnd);
        if (FAILED(hr))
        {
            log.Error(log.APIError(), "Cant create media item");
        }
        m_loadedVideo = videoFile;

        return hr;
    }

    HRESULT SimpleVideoPlayer::Play()
    {
        CriticalSectionLock lock(&m_cs);

        log.Trace("Play requested: thread=%lu player=%p initialized=%d waitForEnd=%d playCount=%d",
            GetCurrentThreadId(), static_cast<void *>(m_pPlayer), m_bInitialized, m_waitForEnd, m_playCount);

        m_desiredState = MFP_MEDIAPLAYER_STATE_PLAYING;

        if (!m_pPlayer || !m_bInitialized)
        {
            log.Error("Cannot play no player initialized");
            return E_FAIL;
        }

        MFP_MEDIAPLAYER_STATE state = MFP_MEDIAPLAYER_STATE_EMPTY;
        log.Trace("Play: GetState begin");
        HRESULT hr = m_pPlayer->GetState(&state);
        log.Trace("Play: GetState returned: hr=0x%08lx state=%d", static_cast<unsigned long>(hr), static_cast<int>(state));
        if (FAILED(hr))
        {
            m_waitForEnd = false;
            return hr;
        }
        if (state == MFP_MEDIAPLAYER_STATE_EMPTY)
        {
            log.Debug("Play called while not loaded");
            return S_OK;
        }

        log.Trace("Play begin");
        hr = m_pPlayer->Play();
        log.Trace("Play returned: hr=0x%08lx", static_cast<unsigned long>(hr));
        log.Debug("Show in Play");
        ShowVideo(true);

        if (FAILED(hr))
        {
            m_waitForEnd = false;
            log.Error(log.APIError(), "Cannot play:");
        }
        return hr;
    }
    HRESULT SimpleVideoPlayer::Stop()
    {
        CriticalSectionLock lock(&m_cs);

        m_desiredState = MFP_MEDIAPLAYER_STATE_STOPPED;
        m_waitForEnd = false;

        if (!m_pPlayer || !m_bInitialized)
        {
            return E_FAIL;
        }
        ShowVideo(false);
        m_pPlayer->SetMute(TRUE);
        MFP_MEDIAPLAYER_STATE state;
        HRESULT hr = m_pPlayer->GetState(&state);
        if (state == MFP_MEDIAPLAYER_STATE_EMPTY)
        {
            log.Debug("Stop called while not loaded");
            return S_OK;
        }

        log.Debug("Stopping");
        return m_pPlayer->Stop();
    }

    void SimpleVideoPlayer::Close()
    {
        CriticalSectionLock lock(&m_cs);
        log.Trace("Close: thread=%lu player=%p initialized=%d desired=%d waitForEnd=%d playCount=%d",
            GetCurrentThreadId(), static_cast<void *>(m_pPlayer), m_bInitialized,
            static_cast<int>(m_desiredState), m_waitForEnd, m_playCount);
        m_desiredState = MFP_MEDIAPLAYER_STATE_EMPTY;
        m_waitForEnd = false;
        if (!m_pPlayer || !m_bInitialized)
        {
            return;
        }
        ShowVideo(false);
        m_pPlayer->Stop();
        m_pPlayer->ClearMediaItem();
        m_loadedVideo = L"";
        if (FAILED(m_pPlayer->Shutdown()))
        {
            log.Error(log.APIError(), "Cant Shutdown player");
        }

        m_pPlayer->Release();
        m_pPlayer = nullptr;

        DestroyWindow(m_hwndVideo);
        m_hwndVideo = nullptr;

        m_bInitialized = false;
        log.Trace("Close completed");
    }

    void SimpleVideoPlayer::Resize()
    {
        if (!m_hwndVideo) return;

        RECT parentRect;
        GetClientRect(GetParent(m_hwndVideo), &parentRect);
        MoveWindow(m_hwndVideo, 0, 0, parentRect.right, parentRect.bottom, TRUE);
    }

    void SimpleVideoPlayer::ParseLoopTimings(const std::wstring &path)
    {
        m_startLoop = 0;
        m_endLoop = 0;
        m_duration = 0;
        m_mutedLoop = false;

        namespace fs = std::filesystem;
        std::wstring timings = fs::path(path).filename().replace_extension().extension().wstring();
        if (timings.size() < 2 )
        {
            return;
        }

        auto start = timings.begin() + 1;
        if (*start == L'm' || *start == L'M')
        {
            m_mutedLoop = true;
            start++;
        }

        auto delim = std::find(start, timings.end(), L'-');

        std::wstring startLoopStr = timings.substr(
            std::distance(timings.begin(), start),
            std::distance(start, delim));

        std::wstring endLoopStr = delim != timings.end()
            ? timings.substr(
                std::distance(timings.begin(), delim + 1) ,
                std::distance(delim + 1, timings.end()))
            : L"";

        try
        {
            m_startLoop = std::stoul(startLoopStr);
            m_endLoop = std::stoul(endLoopStr);
        }
        catch(...){}

    }
    DWORD SimpleVideoPlayer::GetDuration(IMFPMediaPlayer *player)
    {
        DWORD result = 0;
        if (!player)
        {
            return result;
        }

        PROPVARIANT varDuration;
        PropVariantInit(&varDuration);

        log.Trace("GetDuration begin");
        const HRESULT durationResult = player->GetDuration(GUID_NULL, &varDuration);
        log.Trace("GetDuration returned: hr=0x%08lx type=%u", static_cast<unsigned long>(durationResult),
            static_cast<unsigned int>(varDuration.vt));
        if (SUCCEEDED(durationResult))
        {
            result = (DWORD)(varDuration.hVal.QuadPart / 10000);
        }

        PropVariantClear(&varDuration);
        return result;
    }
    HRESULT SimpleVideoPlayer::Rewind(IMFPMediaPlayer *player, DWORD position)
    {
        PROPVARIANT varDuration;
        PropVariantInit(&varDuration);
        varDuration.vt = VT_I8;
        varDuration.hVal.QuadPart = position * 10000;

        HRESULT hr = player->SetPosition(GUID_NULL, &varDuration);
        if (SUCCEEDED(hr))
        {
             hr = player->Play();
        }
        PropVariantClear(&varDuration);
        return hr;

    }

    BOOL SimpleVideoPlayer::ShowVideo(bool bShow)
    {
        if (!m_pPlayer)
        {
            return false;
        }

        HWND hVideoWin = NULL;
        m_pPlayer->GetVideoWindow(&hVideoWin);
        if (hVideoWin)
        {
            if (bShow)
            {
                log.Debug("Show Video Window");
                Resize();
                ShowWindow(hVideoWin, SW_SHOW);
            }
            else
            {
                log.Debug("Hide Video Window");
                ShowWindow(hVideoWin, SW_HIDE);
                UpdateWindow(GetParent(hVideoWin));
            }
        }
        return hVideoWin ? TRUE : FALSE;
    }
}
