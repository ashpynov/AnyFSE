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
#include <exception>
#include "AppUninstaller.hpp"
#include "Logging/LogManager.hpp"
#include "Options/Options.hpp"
#include "Installer/Constants.hpp"
#include "Installer/Admin.hpp"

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
    try
    {
        opt::Parse(lpCmdLine ? lpCmdLine : L"");

        const AnyFSE::Installer::UninstallMode mode =
             !opt::Update() ? AnyFSE::Installer::UninstallMode::Full
            : opt::Version1() ? AnyFSE::Installer::UninstallMode::Update
            : AnyFSE::Installer::UninstallMode::Downgrade;

        namespace c = AnyFSE::Installer::Constants;
        const bool removeAll = opt::HasParam(c::RemoveAllArgument + 1);
        namespace installer = AnyFSE::Installer;
        namespace w = AnyFSE::Wizzard;
        installer::AppUninstaller uninstaller;
        const bool elevated = installer::Admin::IsRunningAsAdministrator();
        DWORD elevationError = ERROR_SUCCESS;
        bool restarted = false;
        if ((removeAll || opt::Silent() || opt::Update()) && !elevated)
        {
            elevationError = installer::Admin::RestartElevated(lpCmdLine, nullptr, opt::Silent());
            if (opt::Silent() || elevationError == ERROR_SUCCESS)
                return (int)elevationError;
        }

        if (opt::Silent())
        {
            uninstaller.Uninstall(mode, [](bool, const std::wstring&) {});
            return ERROR_SUCCESS;
        }

        const bool immediate = removeAll || elevationError != ERROR_SUCCESS;
        const bool onlyAll = immediate || mode != installer::UninstallMode::Full || !uninstaller.CanRemoveCurrentUser();
        const w::ActionCallback action = [&](w::WizzardStage stage, const w::StatusCallback& setStatus) -> HRESULT
        {
            if (elevationError != ERROR_SUCCESS)
                return E_ACCESSDENIED;
            const bool currentUser = stage == w::WizzardStage::UninstallUser;
            if ((currentUser && onlyAll) || (!currentUser && stage != w::WizzardStage::UninstallAll))
                return E_INVALIDARG;
            if (!currentUser && !elevated)
            {
                elevationError = installer::Admin::RestartElevated(c::RemoveAllArgument, GetActiveWindow());
                restarted = elevationError == ERROR_SUCCESS;
                return restarted ? S_FALSE : E_ACCESSDENIED;
            }
            try
            {
                uninstaller.Uninstall(currentUser ? installer::UninstallMode::CurrentUser : mode, setStatus);
                return S_OK;
            }
            catch (const std::exception& error)
            {
                LogManager::GetLogger("Uninstaller").Error(error, "Uninstallation failed");
                return w::E_INSTALATION_ERROR;
            }
        };
        const HRESULT result = w::ShowWizzard(immediate ? w::WizzardId::UninstallProgress : w::WizzardId::Uninstall, action,
            onlyAll ? w::WizzardOption::OnlyAll : w::WizzardOption::None);
        if (!uninstaller.FinishCleanup())
            return ERROR_INSTALL_FAILURE;
        if (elevationError != ERROR_SUCCESS)
            return (int)elevationError;
        return result == S_OK || restarted ? IDOK : result == S_FALSE ? IDCANCEL : ERROR_INSTALL_FAILURE;
    }
    catch (const std::exception &error)
    {
        LogManager::GetLogger("Uninstaller").Error(error, "Uninstallation failed");
        return 1;
    }
    catch (...)
    {
        LogManager::GetLogger("Uninstaller").Error("Uninstallation failed");
        return 1;
    }
}
