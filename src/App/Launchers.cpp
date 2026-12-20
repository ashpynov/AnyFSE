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

#include <string>
#include <filesystem>
#include <windows.h>
#include "Tools/Paths.hpp"
#include "Logging/LogManager.hpp"
#include "Configuration/Config.hpp"
#include "Configuration/EscalationProtection.hpp"
#include "Launchers.hpp"
#include "Tools/Process.hpp"
#include "Tools/Elevated.hpp"
#include "App/Constants.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Packages.hpp"
#include "Tools/WindowClosedEvent.hpp"
#include "Tools/Com.hpp"
#include "App/GamingExperience.hpp"
#include "App/ShellWindow.hpp"


namespace AnyFSE::App::Launchers
{
    static Logger log = LogManager::GetLogger("Launchers");

    bool HasLauncherStartingProcess()
    {
        if (!Config::Launcher.IsTrayAggressive)
        {
            return HasLauncherProcess();
        }

        if (!HasLauncherProcess())
        {
            return false;
        }

        Sleep(1000);

        if (!HasLauncherProcess())
        {
            return false;
        }

        if (IsLauncherActive())
            return HasLauncherProcess();

        Config::Launcher.OnRestating.Notify();

        return HasLauncherProcess() && IsLauncherActive();
    }

    bool WaitLauncherExit()
    {
        while (HANDLE hProcess = Launchers::GetLauncherProcess())
        {
            log.Debug("Start waiting process %#08x for %ls", hProcess, Config::Launcher.Name.c_str());

            Tools::WindowClosedEvent launcherWindowClosed(Config::Launcher.IsTrayAggressive ? GetLauncherWindow(true) : NULL);

            const HANDLE handles[] = {hProcess, launcherWindowClosed.Handle()};

            DWORD waitResult = WAIT_TIMEOUT;
            do
            {
                waitResult = WaitForMultipleObjects(handles[1] ? 2 : 1, handles, FALSE, 10000);
                log.Trace("Wait Result: %s",
                    waitResult == WAIT_TIMEOUT          ? "Timeout"
                    : waitResult == WAIT_OBJECT_0 + 1   ? "Window hidden"
                                                        : "Process completed");

                Config::LoadExitFSEOnHomeExit();

                if (!Config::ExitFSEOnHomeExit
                    || !App::GamingExperience::IsFullscreenMode())
                {
                    CloseHandle(hProcess);
                    return false;
                }

            } while (waitResult == WAIT_TIMEOUT);

            CloseHandle(hProcess);

            if (Config::Launcher.IsTrayAggressive)
                return HasLauncherStartingProcess();

            if (Config::Launcher.OnRestating)
                return HasLauncherProcess();

            // Give the replacement process time to create its window.
            Sleep(1000);
        }
        return false;
    }

    void PlayniteOnBoot()
    {
        if (Config::CleanupFailedStart)
        {
            log.Debug("Cleanup Playnite safe startup flag");

            namespace fs = std::filesystem;
            fs::path path = fs::path(Config::Launcher.StartCommand);

            fs::path configPath = path.parent_path();
            bool isPortable = !fs::exists(configPath.append(L"unins000.exe"));

            if (!isPortable)
            {
                log.Debug("Playnite is not portable, config is in %%APPDATA%%");

                configPath = Paths::AppDataPath() / L"Playnite";
            }

            fs::path flagFile = configPath.append(L"safestart.flag");

            if(fs::exists(flagFile))
            {
                log.Debug("Safestart flag is exist at %s, deleting", flagFile.string().c_str());
                fs::remove(flagFile);
            }
        }
    }

    void PlayniteOnStarted()
    {
        log.Debug("Sending WM_DISPLAYCHANGE");

        HWND hWnd = GetLauncherWindow(true);
        if (!hWnd || !GamingExperience::IsFullscreenMode())
        {
            return;
        }
        // send WM_DISPLAYCHANGED
        HMONITOR hMonitor = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitorInfo = {sizeof(MONITORINFO)};
        if (GetMonitorInfo(hMonitor, &monitorInfo))
        {
            PostMessage(HWND_BROADCAST, WM_DISPLAYCHANGE, 32,
                MAKELPARAM(
                    monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
                    monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top
            ));
        }
        FocusLauncher();  // Attempt to fix activation of playnite
    }

    void GeForceBorderless()
    {
        HWND hWnd = GetLauncherWindow(true, true);
        if (!hWnd)
            return;

        const LONG_PTR oldStyle = GetWindowLongPtr(hWnd, GWL_STYLE);
        const LONG_PTR newStyle = (oldStyle & ~WS_OVERLAPPEDWINDOW) | (GamingExperience::IsFullscreenMode() ? WS_MAXIMIZE : WS_OVERLAPPEDWINDOW);
        if (oldStyle == newStyle)
            return;

        SetWindowLongPtr(hWnd, GWL_STYLE, newStyle);
        SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    void StartLauncher(bool elevated)
    {
        if (elevated)
        {
            Elevated::StartLauncher();
            return;
        }

        log.Debug("Start Launcher: %ls params: %ls",
            Config::Launcher.StartCommand.c_str(),
            Config::Launcher.StartArg.c_str()
        );
        const DWORD error = Process::StartProcess(Config::Launcher.StartCommand, Config::Launcher.StartArg);
        if (error != ERROR_SUCCESS)
        {
            log.Error(log.APIError(error), "Can't start launcher:" );
        }
    }

    bool IsLauncherActive()
    {
        return GetLauncherWindow(true);
    }

    bool IsLauncherActiveOrMinimized()
    {
        return GetLauncherWindow(true) != NULL;
    }

    bool IsLauncherMinimized()
    {
        HWND hWnd = GetLauncherWindow(true);
        return hWnd && IsIconic(hWnd);
    }

    bool IsLauncherInTray()
    {
        HWND hWnd = GetLauncherWindow(true, true);
        return hWnd && !IsWindowVisible(hWnd);
    }

    void FocusLauncher()
    {
        log.Debug("Focusing Launcher");

        if (!Config::Launcher.ActivationProtocol.empty())
        {
            if (Config::Launcher.ActivationProtocol[0]==L'@')
            {
                Process::StartProcess(Config::Launcher.StartCommand, Config::Launcher.StartArg);
            }
            else
            {
                Process::StartProtocol(Config::Launcher.ActivationProtocol);
            }
            return;
        }

        HWND launcherHwnd = GetLauncherWindow(true, true);
        if (launcherHwnd)
        {
            if (GamingExperience::IsFullscreenMode())
            {
                try
                {
                    Com::Scope com;
                    TRY(ShellWindow::SwitchTo(launcherHwnd));
                }
                catch (const std::exception &error)
                {
                    log.Warn(error, "Cannot switch to launcher shell view");
                }
            }
            Process::BringWindowToForeground(launcherHwnd, SW_SHOWMAXIMIZED);
        }
    }

    HWND GetLauncherWindow(bool includeMinimized, bool includeTray)
    {
        return GetLauncherWindow(Config::Launcher, includeMinimized, includeTray);
    }

    HWND GetLauncherWindow(const LauncherConfig& launcher, bool includeMinimized, bool includeTray)
    {
        HWND launcherHwnd = nullptr;

        if (!launcher.AppUserModelID.empty())
        {
            std::vector<DWORD> pids = Tools::Packages::GetAppProcessIds(launcher.AppUserModelID);
            std::set<DWORD> processIds(pids.begin(), pids.end());
            launcherHwnd = Process::GetWindow(
                processIds,
                launcher.ExStyle,
                launcher.ClassName,
                launcher.WindowTitle,
                WS_VISIBLE,
                launcher.NoStyle
            );
        }

        DWORD visibility = includeTray ? 0 : WS_VISIBLE;

        if (!launcherHwnd)
        {
            launcherHwnd = Process::GetWindow(
                launcher.ProcessName, launcher.ExStyle,
                launcher.ClassName, launcher.WindowTitle,
                visibility, launcher.NoStyle
            );
        }

        if (!launcherHwnd && includeMinimized)
        {
            launcherHwnd = Process::GetWindow(
                launcher.ProcessName, launcher.ExStyle,
                launcher.ClassName, launcher.WindowTitle,
                WS_MINIMIZE, launcher.NoStyle
            );
        }

        if (!launcherHwnd)
        {
            launcherHwnd = Process::GetWindow(
                launcher.ProcessNameAlt, launcher.ExStyleAlt,
                launcher.ClassNameAlt, launcher.WindowTitleAlt,
                visibility, launcher.NoStyle
            );
        }

        if (!launcherHwnd && includeMinimized)
        {
            launcherHwnd = Process::GetWindow(
                launcher.ProcessNameAlt, launcher.ExStyleAlt,
                launcher.ClassNameAlt, launcher.WindowTitleAlt,
                WS_MINIMIZE, launcher.NoStyle
            );
        }

        return launcherHwnd;
    }

    bool HasLauncherProcess()
    {
        return (!Config::Launcher.AppUserModelID.empty() && !Tools::Packages::GetAppProcessIds(Config::Launcher.AppUserModelID).empty())
            || 0 != Process::FindFirstByName(Config::Launcher.ProcessName)
            || 0 != Process::FindFirstByName(Config::Launcher.ProcessNameAlt)
            || 0 != Process::FindFirstByExe(Config::Launcher.StartCommand)
            || IsLauncherActiveOrMinimized();
    }

    HANDLE GetLauncherProcess()
    {
        DWORD processId = 0;

        HWND hWnd = GetLauncherWindow(true);
        if (hWnd)
        {
            GetWindowThreadProcessId(hWnd, &processId);
        }

        if (processId == 0)
        {
            return NULL;
        }

        // Open process with desired access
        return OpenProcess(
            SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,
            FALSE,
            processId
        );
    }

    void LaunchStartupApps(bool asAdmin)
    {
        log.Debug("Launching Startup Applications (AsAdmin=%d)", asAdmin);
        for (const auto &app : Config::StartupApps)
        {
            if (app.Enabled && app.AsAdmin == asAdmin)
            {
                log.Debug("Launching: %ls %ls", app.Path.c_str(), app.Args.c_str() );
                if (asAdmin) EscalationProtection::Start(app.Path, app.Args, false);
                else Process::StartProcess(app.Path, app.Args);
            }
        }
    }

    bool HasStartupApps(bool asAdmin)
    {
        for (const auto &app : Config::StartupApps)
        {
            if (app.Enabled && app.AsAdmin == asAdmin)
            {
                return true;
            }
        }
        return false;
    }

    bool IsPlaynite(LauncherType type)
    {
        return type == LauncherType::PlayniteFullscreen || type == LauncherType::PlayniteDesktop ;
    }

    bool PlayniteSwapLauncher()
    {
        if (Process::FindFirstByName(Config::Launcher.ProcessNameAlt) != 0)
        {
            std::wstring path = std::filesystem::path(Config::Launcher.StartCommand).parent_path();
            Config::GetLauncherDefaults(
                Config::Launcher.Type == LauncherType::PlayniteFullscreen
                    ? LauncherType::PlayniteDesktop
                    : LauncherType::PlayniteFullscreen,
                path,
                Config::Launcher
            );
        }
        return false;
    }

    bool SteamSwapLauncher()
    {
        std::wstring path = std::filesystem::path(Config::Launcher.StartCommand).parent_path();

        LauncherConfig steamBpm;
        Config::GetLauncherDefaults(LauncherType::SteamBigPicture, path, steamBpm);

        LauncherConfig steam;
        Config::GetLauncherDefaults(LauncherType::Steam, path, steam);

        if (Process::FindFirstByName(Config::Launcher.ProcessName) == 0)
            return false;

        if (Config::Launcher.Type != steamBpm.Type && Launchers::GetLauncherWindow(steamBpm, true))
        {
            log.Debug("Swap Steam launher to Seam BPM mode");
            Config::Launcher = steamBpm;
            return true;
        }
        else if (Config::Launcher.Type != steam.Type && Launchers::GetLauncherWindow(steam, true, true))
        {
            log.Debug("Swap Steam BMP launher to Seam mode");
            Config::Launcher = steam;
            HWND hWnd = GetLauncherWindow(true, true);
            if (hWnd)
            {
                ShowWindow(hWnd, SW_MINIMIZE);
                ShowWindow(hWnd, SW_SHOWMAXIMIZED);
            }

            return true;
        }

        return false;
    }
}
