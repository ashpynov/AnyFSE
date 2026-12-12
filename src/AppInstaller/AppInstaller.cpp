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
#include <shlobj.h>
#include <objbase.h>
#include <string>
#include <vector>
#include <fstream>
#include <thread>
#include <map>

#include "AppInstaller.hpp"
#include "Configuration/Config.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Registry.hpp"
#include "InstallMode.hpp"
#include <memory>
#include "Tools/Admin.hpp"
#include "Resource.h"
#include "Logging/LogManager.hpp"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Window.hpp"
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
    // Initialize common controls
    INITCOMMONCONTROLSEX icex = {sizeof(icex)};
    icex.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    return AnyFSE::AppInstaller().Main(hInstance, lpCmdLine);
}
namespace AnyFSE
{
    Logger log = LogManager::GetLogger("Installer");

    int AppInstaller::Main(HINSTANCE hInstance, const wchar_t *arguments)
    {
        try
        {
            namespace c = App::Constants;
            int argumentCount = 0;
            const std::unique_ptr<void, decltype(&LocalFree)> argumentList(CommandLineToArgvW(GetCommandLine(), &argumentCount), LocalFree);
            if (!argumentList) return 1;
            const wchar_t *const *values = static_cast<wchar_t **>(argumentList.get());
            bool silent = false;
            bool autoUpdate = false;
            for (int index = 1; index < argumentCount; ++index)
            {
                silent = silent || _wcsicmp(values[index], c::InstallerSilentArgument) == 0;
                autoUpdate = autoUpdate || _wcsicmp(values[index], c::InstallerAutoUpdateArgument) == 0;
            }

            Tools::Localization::InitializeFromLocales();
            const bool elevated = Admin::IsRunningAsAdministrator();
            const std::wstring installedVersion = Registry::ReadString(registryPath, c::UninstallDisplayVersionRegValue);
            const bool installed = std::filesystem::is_regular_file(Paths::InstallPath() / c::AnyFseExe);
            const Installer::InstallMode mode = Installer::SelectInstallMode(false, installed, autoUpdate,
                installedVersion, Unicode::to_wstring(VER_DISPLAY_VERSION_STR));
            if (mode == Installer::InstallMode::RegisterOnly)
            {
                const HRESULT registration = elevated ? Elevated::HasRegistration() : (Config::IsConfigured() ? S_OK : S_FALSE);
                if (FAILED(registration))
                {
                    log.Error("Cannot check user registration: 0x%08lX", static_cast<unsigned long>(registration));
                }
                if (registration == S_FALSE)
                {
                    if (!elevated)
                    {
                        const DWORD result = Process::StartProcess(Paths::InstallPath() / c::AnyFseExe,
                            silent ? c::RegisterSilentArguments : L"", silent);
                        if (result == ERROR_SUCCESS && silent) Elevated::StartBackground();
                        return static_cast<int>(result);
                    }
                    const HRESULT result = silent ? Elevated::RegisterSilent() : Elevated::RegisterDialog();
                    if (result == S_OK && silent) Elevated::StartBackground();
                    return FAILED(result) ? 1 : 0;
                }
            }
            if (!elevated) return RestartElevated(arguments) ? 0 : 1;

            m_isUpdate = mode != Installer::InstallMode::Install;
            return silent ? SilentInstall() : Show(hInstance);
        }
        catch (const std::exception &error)
        {
            log.Error(error, "Installer startup failed");
            return 1;
        }
    }

    int AppInstaller::Show(HINSTANCE hInstance)
    {
        m_hInstance = hInstance;
        size_t size = sizeof(DLGTEMPLATE) + sizeof(WORD) * 3; // menu, class, title
        HGLOBAL hGlobal = GlobalAlloc(GHND, size);

        LPDLGTEMPLATE dlgTemplate = (LPDLGTEMPLATE)GlobalLock(hGlobal);

        dlgTemplate->style = DS_MODALFRAME | WS_POPUP | WS_CLIPCHILDREN | WS_CAPTION | WS_MINIMIZEBOX;
        dlgTemplate->dwExtendedStyle = WS_EX_WINDOWEDGE | WS_EX_APPWINDOW | WS_EX_COMPOSITED;
        dlgTemplate->cdit = 0;  // No controls
        dlgTemplate->x = 0;
        dlgTemplate->y = 0;
        dlgTemplate->cx = 0;
        dlgTemplate->cy = 0;

        // No menu, class, or title
        WORD* ptr = (WORD*)(dlgTemplate + 1);
        *ptr++ = 0; // No menu
        *ptr++ = 0; // Default dialog class
        *ptr++ = 0; // No title

        GlobalUnlock(hGlobal);

        INT_PTR res = DialogBoxIndirectParam(hInstance, dlgTemplate, NULL, DialogProc, (LPARAM)this);

        GlobalFree(hGlobal);
        if (res == -1)
        {
            log.Error(log.APIError(),"Cant create settings dialog)");
        }
        return (int)res;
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

    void AppInstaller::CenterDialog(HWND hwnd)
    {
        int screenWidth = GetSystemMetrics(SM_CXSCREEN);
        int screenHeight = GetSystemMetrics(SM_CYSCREEN);

        int cx = m_theme.DpiScale(Layout_DialogWidth);
        int cy = m_theme.DpiScale(Layout_DialogHeight);

        // Calculate center position
        int x = (screenWidth - cx) / 2;
        int y = (screenHeight - cy) / 2;

        // Move dialog to center
        SetWindowPos(hwnd, NULL, x, y, cx, cy, SWP_NOZORDER);
    }

    INT_PTR AppInstaller::DialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        AppInstaller *This = nullptr;

        if (msg == WM_INITDIALOG)
        {
            // Store 'this' pointer in window user data
            This = (AppInstaller *)lParam;
            SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)This);
            This->m_hDialog = hwnd;
        }
        else
        {
            // Get 'this' pointer from window user data
            This = (AppInstaller *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
        }

        if (This)
        {
            return This->InstanceDialogProc(hwnd, msg, wParam, lParam);
        }

        return FALSE;
    }

    INT_PTR AppInstaller::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_INITDIALOG:
            {
                m_theme.AttachDlg(hwnd);
                SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)::LoadIcon(m_hInstance, MAKEINTRESOURCE(IDI_INSTALLER_ICON)));
                SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)LoadImage(m_hInstance, MAKEINTRESOURCE(IDI_INSTALLER_ICON), IMAGE_ICON,
                    GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
                CenterDialog(hwnd);
                OnInitDialog(hwnd);
                m_theme.DpiUnscaleChilds(hwnd, m_designedPositions);
                RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            }
            return TRUE;

        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
            case IDCANCEL:
                OnCancel();
                return TRUE;
            }
            break;
        case WM_DPICHANGED:
            {
                const bool suspendRedraw = (GetWindowLongPtr(hwnd, GWL_STYLE) & WS_VISIBLE) != 0;
                if (suspendRedraw)
                    SendMessage(hwnd, WM_SETREDRAW, FALSE, 0);
                m_theme.DpiScaleChilds(hwnd, m_designedPositions);
                if (suspendRedraw)
                    SendMessage(hwnd, WM_SETREDRAW, TRUE, 0);
                RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            }
            return TRUE;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED && !m_designedPositions.empty())
                RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            return TRUE;
        case WM_NCACTIVATE:
            {
                BOOL active = (BOOL)wParam;
                if (!active && lParam != -1)
                {
                    HWND nextActive = (HWND)lParam;
                    active = nextActive && (IsChild(hwnd, nextActive) || GetAncestor(nextActive, GA_ROOTOWNER) == hwnd);
                }
                SetWindowLongPtr(hwnd, DWLP_MSGRESULT, DefWindowProc(hwnd, msg, active, lParam));
            }
            return TRUE;
        case WM_PAINT:
        case WM_PRINTCLIENT:
            OnPaint(hwnd, msg == WM_PRINTCLIENT ? (HDC)wParam : nullptr);
            return TRUE;
        case WM_PRINT:
            SetWindowLongPtr(hwnd, DWLP_MSGRESULT, DefWindowProc(hwnd, msg, wParam, lParam));
            return TRUE;
        case WM_ERASEBKGND:
            OnErase((HDC)wParam, (HWND)lParam);
            return TRUE;
        }
        return FALSE;
    }

    void AppInstaller::OnInitDialog(HWND hwnd)
    {
        UpdateDialogTitle();

        CreatePage();

        if (!GamingExperience::ApiIsAvailable)
        {
            ShowErrorPage(
                Translate(L"notSupportedCaption"),
                Translate(L"notSupportedDescription"),
                Icon_Error
            );
        }
        else
        {
            ShowWelcomePage();
        }
    }

    void AppInstaller::UpdateDialogTitle()
    {
        std::wstring title = TranslateF(
            m_isUpdate ? L"updaterWindowTitle" : L"installerWindowTitle",
            Unicode::to_wstring(APP_VERSION).c_str());
        SetWindowText(m_hDialog, title.c_str());
    }

    void AppInstaller::OnPaint(HWND hwnd, HDC targetDC)
    {
        FluentDesign::DoubleBuferedPaint paint(hwnd, targetDC);
        DrawDialog(paint.MemDC(), paint.ClientRect());
    }

    void AppInstaller::OnErase(HDC hdc, HWND child)
    {
        RECT dialogRect;
        GetClientRect(m_hDialog, &dialogRect);

        if(child)
        {
            RECT clientRect;
            GetClientRect(child, &clientRect);

            RECT childRect = clientRect;
            Window::GetChildRect(child, &childRect);

            float panelHeight = dialogRect.bottom - m_theme.DpiScaleF(Layout_Margins + Layout_ButtonHeight + Layout_ButtonPadding);

            HBRUSH hBrush = CreateSolidBrush(m_theme.GetColorRef(
                childRect.top >= panelHeight ? Theme::Colors::Footer : Theme::Colors::Dialog
            ));

            FillRect(hdc, &clientRect, hBrush);
            DeleteObject(hBrush);

            if ( child == GetFocus())
            {
                m_theme.DrawChildFocus(hdc, child, child);
            }
        }
        else
        {
            DrawDialog(hdc, dialogRect);
        }
        SetWindowLongPtr(m_hDialog, DWLP_MSGRESULT, 1);
    }

    void AppInstaller::DrawDialog(HDC hdc, RECT clientRect)
    {
        using namespace Gdiplus;
        using namespace FluentDesign;

        Graphics graphics(hdc);
        RectF rect = ToRectF(clientRect);
        rect.Inflate(1, 1);

        graphics.SetSmoothingMode(SmoothingModeAntiAlias);

        float footerHeight = m_theme.DpiScaleF(Layout_Margins + Layout_ButtonHeight + Layout_ButtonPadding);

        RectF panelRect = rect;
        panelRect.Height = rect.Height - footerHeight + 1;

        SolidBrush panelBrush(m_theme.GetColor(Theme::Colors::Dialog));
        graphics.FillRectangle(&panelBrush, panelRect);

        RectF footerRect = rect;
        footerRect.Y = panelRect.GetBottom() - 1;
        footerRect.Height = footerHeight;

        SolidBrush footerBrush(m_theme.GetColor(Theme::Colors::Footer));
        graphics.FillRectangle(&footerBrush, footerRect);

        for (auto &a : m_designedPositions)
        {
            if (IsWindowVisible(a.first))
            {
                m_theme.DrawChildFocus(hdc, m_hDialog, a.first);
            }
        }
    }

    void AppInstaller::OnCancel()
    {
        EndDialog(m_hDialog, IDCANCEL);
    }

}
