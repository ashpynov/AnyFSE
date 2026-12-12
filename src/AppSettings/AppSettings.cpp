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


#include <windows.h>
#include "Logging/LogManager.hpp"
#include "Configuration/Config.hpp"
#include "Tools/Process.hpp"
#include "Tools/Localization.hpp"
#include "Tools/Paths.hpp"
#include "Tools/HomeApp.hpp"
#include "App/Constants.hpp"

#include "AppSettings/SettingsDialog.hpp"
#include "AppRegister/AppRegister.hpp"

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")


BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{

    return TRUE;
}

__declspec(dllexport)
int WINAPI Main(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    if (lpCmdLine && _stricmp(lpCmdLine, AnyFSE::App::Constants::RegisterSilentArgumentsA) == 0)
        return AnyFSE::App::Register(false) ? ERROR_SUCCESS : static_cast<int>(GetLastError());

    HWND hDialogWnd = FindWindow(AnyFSE::App::AppSettings::Settings::SettingsDialog::DialogClassName, NULL);
    if (hDialogWnd)
    {
        ShowWindow(hDialogWnd, SW_SHOWNORMAL);
        Process::BringWindowToForeground(hDialogWnd);
        return 0;
    }

    Config::Load();
    Config::LoadLauncherSettings();
    Config::GetStartupConfigured();
    AnyFSE::Tools::Localization::Initialize(Config::Locale);

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    if (!AnyFSE::App::IsRegistered())
    {
        const INT_PTR registrationResult = AnyFSE::App::ShowRegisterDialog();
        if (registrationResult != IDOK || !AnyFSE::App::IsRegistered())
            return registrationResult == -1 ? 1 : IDCANCEL;
        Config::Load();
        Config::LoadLauncherSettings();
        Config::GetStartupConfigured();
    }
    AnyFSE::Logging::LogManager::Initialize("AnyFSE.Settings", Config::LogLevel, Config::LogPath);

    bool registerHomeApp = false;
    int result = 0;
    do
    {
        const std::wstring launcherName = Config::Launcher.Name;
        const std::wstring launcherPath = Config::Launcher.StartCommand;
        result = (int)AnyFSE::App::AppSettings::Settings::SettingsDialog().Show(hInstance);
        registerHomeApp = registerHomeApp || launcherName != Config::Launcher.Name || launcherPath != Config::Launcher.StartCommand;
    } while (result == IDRETRY);

    // Apply the final launcher once all settings dialogs have closed, including language changes.
    if (registerHomeApp)
    {
        HomeApp::Register(Config::Launcher);
    }
    return result;
};

