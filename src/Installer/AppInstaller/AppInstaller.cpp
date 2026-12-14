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
#include <commctrl.h>
#include <shellapi.h>
#include <string>
#include <filesystem>

#include "AppInstaller.hpp"
#include "Installer/Constants.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Registry.hpp"
#include "Options/Options.hpp"
#include "Tools/Admin.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Process.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Localization.hpp"
#include "App/GamingExperience.hpp"

#pragma comment(lib, "delayimp.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "ComCtl32.lib")
#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "gdi32.lib")


#pragma comment(linker, "\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    opt::Parse(lpCmdLine ? lpCmdLine : L"");

    // Initialize common controls
    INITCOMMONCONTROLSEX icex = {sizeof(icex)};
    icex.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    return AnyFSE::Installer::AppInstaller().Main(hInstance, lpCmdLine);
}
namespace AnyFSE::Installer
{
    Logger log = LogManager::GetLogger("Installer");

    int AppInstaller::Main(HINSTANCE hInstance, const wchar_t *arguments)
    {
        try
        {
            namespace c = App::Constants;
            Tools::Localization::InitializeFromLocales();
            const bool elevated = Admin::IsRunningAsAdministrator();
            const std::wstring installedVersion = Registry::ReadString(Constants::UninstallAnyFseRegKey, L"DisplayVersion");
            const bool installed = std::filesystem::is_regular_file(Paths::InstallPath() / c::AnyFseExe);
            const InstallMode mode = SelectInstallMode(false, installed, opt::Update(), installedVersion);
            if (mode == InstallMode::RegisterOnly)
            {
                const HRESULT registration = elevated ? Elevated::HasRegistration()
                    : (Packages::IsPackageInstalled(Paths::PackageFamilyName()) ? S_OK : S_FALSE);
                if (FAILED(registration))
                {
                    log.Error("Cannot check user registration: 0x%08lX", (unsigned long)registration);
                }
                if (registration == S_FALSE)
                {
                    if (!elevated)
                    {
                        const DWORD result = Process::StartProcess(Paths::InstallPath() / c::AnyFseExe,
                            opt::Silent() ? c::RegisterSilentArguments : c::RegisterArgument, opt::Silent());
                        if (result == ERROR_SUCCESS && opt::Silent()) Elevated::StartBackground();
                        return (int)result;
                    }
                    const HRESULT result = opt::Silent() ? Elevated::RegisterSilent() : Elevated::RegisterDialog();
                    if (result == S_OK && opt::Silent()) Elevated::StartBackground();
                    return FAILED(result) ? 1 : 0;
                }
            }
            if (!elevated) return RestartElevated(arguments) ? 0 : 1;

            m_isUpdate = mode != InstallMode::Install;
            return opt::Silent() ? SilentInstall() : Show(hInstance);
        }
        catch (const std::exception &error)
        {
            log.Error(error, "Installer startup failed");
            return 1;
        }
    }

    int AppInstaller::SilentInstall()
    {
        try
        {
            Tools::Localization::InitializeFromLocales();
            if (!GamingExperience::ApiIsAvailable)
            {
                log.Error("Gaming Experience API is not available");
                return 1;
            }
            return OnInstall() ? 0 : 1;
        }
        catch (const std::exception &error)
        {
            log.Error(error, "Silent installation failed");
            return 1;
        }
    }

    bool AppInstaller::RestartElevated(const wchar_t *arguments)
    {
        static constexpr wchar_t ElevationVerb[] = L"runas";
        SHELLEXECUTEINFO info = {sizeof(info)};
        info.lpVerb = ElevationVerb;
        info.lpFile = Paths::ExeFileName().c_str();
        info.lpParameters = arguments;
        info.nShow = SW_SHOWNORMAL;
        if (ShellExecuteEx(&info))
            return true;
        log.Error(log.APIError(), "Cannot restart installer as administrator");
        MessageBox(nullptr, Translate(L"insufficientPermissionsDescription").c_str(),
            Translate(L"insufficientPermissionsCaption").c_str(), MB_OK | MB_ICONERROR);
        return false;
    }

}
