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
        installer::AppUninstaller::Pages initialPage = removeAll ? installer::AppUninstaller::Progress : installer::AppUninstaller::Welcome;
        DWORD elevationError = ERROR_SUCCESS;
        if ((removeAll || opt::Silent() || opt::Update()) && !installer::Admin::IsRunningAsAdministrator())
        {
            elevationError = installer::Admin::RestartElevated(lpCmdLine, nullptr, opt::Silent());
            if (opt::Silent() || elevationError == ERROR_SUCCESS)
                return (int)elevationError;
            initialPage = installer::AppUninstaller::Error;
        }

        if (opt::Silent())
        {
            AnyFSE::Installer::AppUninstaller().Uninstall(mode);
            return 0;
        }

        // Initialize common controls
        INITCOMMONCONTROLSEX icex = {sizeof(icex)};
        icex.dwICC = ICC_STANDARD_CLASSES;
        InitCommonControlsEx(&icex);
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        const INT_PTR result = installer::AppUninstaller().Show(hInstance, mode, initialPage);
        return elevationError == ERROR_SUCCESS ? (int)result : (int)elevationError;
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
