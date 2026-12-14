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

#pragma once

#include <windows.h>
#include "Configuration/Config.hpp"

namespace AnyFSE::App::Launchers
{
    void PlayniteOnBoot();
    void PlayniteOnStarted();
    void GeForceOnStarted();

    bool WaitLauncherExit();

    void StartLauncher(bool elevated = false);
    bool IsLauncherActive();
    bool IsLauncherActiveOrMinimized();
    bool IsLauncherMinimized();
    bool IsLauncherInTray();

    void FocusLauncher();
    void FitLauncherWindowToMonitor(HWND hWnd = NULL);
    HWND GetLauncherWindow(bool includeMinimized, bool includeTray = false);
    HWND GetLauncherWindow(const Configuration::LauncherConfig &launcher, bool includeMinimized, bool includeTray = false);
    bool HasLauncherProcess();
    HANDLE GetLauncherProcess();
    // Only enabled applications with the requested AsAdmin value are selected.
    void LaunchStartupApps(bool asAdmin);
    bool HasStartupApps(bool asAdmin);

    bool IsPlaynite(Configuration::LauncherType type);
    bool PlayniteSwapLauncher();
    bool SteamSwapLauncher();
}
