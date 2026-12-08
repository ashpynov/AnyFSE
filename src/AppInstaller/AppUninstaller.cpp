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
#include <thread>
#include <filesystem>

#include "AppUninstaller.hpp"
#include "Resource.h"
#include "Logging/LogManager.hpp"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Window.hpp"
#include "Tools/Process.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Localization.hpp"
#include "App/Constants.hpp"
#include "App/GamingExperience.hpp"
#include "AppElevated/AppElevated.hpp"
#include "Ally/Services.hpp"
#include "AppInstaller/ScheduledTask.hpp"


#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "ComCtl32.lib")
#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "gdi32.lib")


#pragma comment(linker, "\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace
{
    struct UninstallOptions
    {
        bool silent = false;
        AnyFSE::UninstallMode mode = AnyFSE::UninstallMode::Full;
    };

    UninstallOptions ParseUninstallOptions(LPWSTR lpCmdLine)
    {
        const std::wstring commandLine = lpCmdLine ? lpCmdLine : L"";
        UninstallOptions options;
        options.silent = commandLine.find(L"/s") != std::wstring::npos || commandLine.find(L"-s") != std::wstring::npos;
        const bool update = commandLine.find(L"/u") != std::wstring::npos || commandLine.find(L"-u") != std::wstring::npos;
        if (update)
        {
            const bool v1 = commandLine.find(L"/v1") != std::wstring::npos || commandLine.find(L"-v1") != std::wstring::npos;
            options.mode = v1 ? AnyFSE::UninstallMode::Update : AnyFSE::UninstallMode::Downgrade;
        }
        return options;
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    const UninstallOptions options = ParseUninstallOptions(lpCmdLine);
    if (options.silent)
    {
        try
        {
            AnyFSE::AppUninstaller().Uninstall(options.mode);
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
        return 0;
    }
    else
    {
        // Initialize common controls
        INITCOMMONCONTROLSEX icex = {sizeof(icex)};
        icex.dwICC = ICC_STANDARD_CLASSES;
        InitCommonControlsEx(&icex);
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        return (int)AnyFSE::AppUninstaller().Show(hInstance, options.mode);
    }
}
namespace AnyFSE
{
    Logger log = LogManager::GetLogger("Uninstaller");

    INT_PTR AppUninstaller::Show(HINSTANCE hInstance, UninstallMode mode)
    {
        m_hInstance = hInstance;
        m_mode = mode;

        Tools::Localization::InitializeFromLocales();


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
            log.Error(log.APIError(),"Cant create uninstaller dialog)");
        }
        return res;
    }

    void AppUninstaller::CenterDialog(HWND hwnd)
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

    INT_PTR AppUninstaller::DialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        AppUninstaller *This = nullptr;

        if (msg == WM_INITDIALOG)
        {
            // Store 'this' pointer in window user data
            This = (AppUninstaller *)lParam;
            SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)This);
            This->m_hDialog = hwnd;
        }
        else
        {
            // Get 'this' pointer from window user data
            This = (AppUninstaller *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
        }

        if (This)
        {
            return This->InstanceDialogProc(hwnd, msg, wParam, lParam);
        }

        return FALSE;
    }

    INT_PTR AppUninstaller::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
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

    void AppUninstaller::OnInitDialog(HWND hwnd)
    {
        CreatePage();
        UpdateDialogTitle();

        ShowWelcomePage();
    }

    void AppUninstaller::OnPaint(HWND hwnd, HDC targetDC)
    {
        FluentDesign::DoubleBuferedPaint paint(hwnd, targetDC);
        DrawDialog(paint.MemDC(), paint.ClientRect());
    }

    void AppUninstaller::OnErase(HDC hdc, HWND child)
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

    void AppUninstaller::DrawDialog(HDC hdc, RECT clientRect)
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

    void AppUninstaller::OnCancel()
    {
        EndDialog(m_hDialog, IDCANCEL);
    }

    namespace fs = std::filesystem;

    bool AppUninstaller::CanDeleteFile(const std::wstring& name)
    {
        HANDLE file = CreateFileW(
            name.c_str(),
            DELETE,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);

        if (file == INVALID_HANDLE_VALUE)
        {
            const DWORD error = GetLastError();
            return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
        }

        CloseHandle(file);
        return true;
    }

    bool AppUninstaller::DeleteFileWithRetry(const std::wstring& name, DWORD timeoutMs)
    {
        const DWORD startTick = GetTickCount();

        while (!CanDeleteFile(name) &&
               GetTickCount() - startTick < timeoutMs)
        {
            Sleep(100);
        }

        return DeleteFileW(name.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
    }

    std::list<HWND> AppUninstaller::CreatePage()
    {
        RECT rc;
        GetClientRect(m_hDialog, &rc);

        rc.left += m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2);
        InflateRect(&rc, -m_theme.DpiScale(Layout_Margins), -m_theme.DpiScale(Layout_Margins));
        int width = rc.right - rc.left;

        std::list<HWND> page;

        page.push_back(m_imageStatic.Create(m_hDialog,
            rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins),
            rc.top + m_theme.DpiScale(Layout_ImageTop),
            m_theme.DpiScale(Layout_ImageWidth),
            m_theme.DpiScale(Layout_ImageWidth)
        ));

        page.push_back( m_captionStatic.Create(m_hDialog,
            rc.left,
            rc.top,
            width,
            m_theme.DpiScale(Layout_CaptionHeight)
        ));

        page.push_back( m_textStatic.Create(m_hDialog,
            rc.left,
            rc.top + m_theme.DpiScale(Layout_CaptionHeight),
            width,
            rc.bottom - rc.top - m_theme.DpiScale(Layout_CaptionHeight + Layout_ButtonHeight + Layout_ButtonPadding)
        ));

        page.push_back( m_leftButton.Create(m_hDialog,
            rc.right - m_theme.DpiScale(Layout_ButtonWidth * 2 + Layout_ButtonPadding),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth),
            m_theme.DpiScale(Layout_ButtonHeight)
        ).GetHwnd());

        page.push_back( m_rightButton.Create(m_hDialog,
            rc.right - m_theme.DpiScale(Layout_ButtonWidth),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth),
            m_theme.DpiScale(Layout_ButtonHeight)
        ).GetHwnd());

        page.push_back(m_languageButton
            .Create(m_hDialog,
                rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2),
                rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
                m_theme.DpiScale(Layout_ButtonHeight * 2),
                m_theme.DpiScale(Layout_ButtonHeight))
            .SetIcon(L"\xE164")
            .SetFlat(true)
            .GetHwnd()
        );

        page.push_back(m_logButton.Create(m_hDialog,
            rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth * 2), m_theme.DpiScale(Layout_ButtonHeight))
            .SetText(Translate(L"showLogBtn"))
            .SetLinkStyle()
            .GetHwnd());
        m_logButton.SetSize(m_theme.DpiScale(Layout_ButtonWidth * 2), m_theme.DpiScale(Layout_ButtonHeight));
        m_logButton.OnChanged = []() { Process::ShowInFolder(LogManager::Path()); };
        m_logButton.Show(false);

        PopulateLanguageMenu();
        m_languageButton.Show(false);

        m_captionStatic.SetLarge(true);
        m_captionStatic.SetColor(Theme::Colors::TextAccented);

        return page;
    }

    void AppUninstaller::ShowPage(
        const std::wstring &icon,
        const std::wstring &caption,
        const std::wstring &text,
        const std::wstring &buttonRight,
        const std::function<void()> &callbackRight,
        const std::wstring &buttonLeft,
        const std::function<void()> &callbackLeft)
    {
        const bool suspendRedraw = (GetWindowLongPtr(m_hDialog, GWL_STYLE) & WS_VISIBLE) != 0;
        if (suspendRedraw)
            SendMessage(m_hDialog, WM_SETREDRAW, FALSE, 0);

        m_logButton.Show(false);
        m_imageStatic.LoadIcon(icon.empty() ? Paths::ExeFileName().native() : icon, 128);

        m_captionStatic.SetText(caption);
        m_textStatic.SetText(text);
        m_rightButton.SetText(buttonRight);
        m_rightButton.OnChanged = callbackRight;

        if( !buttonLeft.empty())
        {
            m_leftButton.SetText(buttonLeft);
            m_leftButton.OnChanged = callbackLeft;
            m_leftButton.Show(true);
        }
        else
        {
            m_leftButton.Show(false);
        }

        if (suspendRedraw)
            SendMessage(m_hDialog, WM_SETREDRAW, TRUE, 0);
        RedrawWindow(m_hDialog, NULL, NULL, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_UPDATENOW);
    }

    void AppUninstaller::ShowWelcomePage()
    {
        m_languageButton.Show(true);
        ShowPage(Icon_Delete,
            Translate(L"uninstallerWelcomeCaption"),
            Translate(L"uninstallerWelcomeDescription"),
            Translate(L"cancelBtn"), delegate(OnCancel),
            Translate(L"uninstallBtn"), delegate(OnUninstall)
        );
    }

    void AppUninstaller::ShowCompletePage()
    {
        m_languageButton.Show(false);
        ShowPage(Icon_Done,
            Translate(L"doneBtn"),
            Translate(L"uninstallerDoneDescription"),
            Translate(L"doneBtn"), delegate(OnDone)
        );
    }

    bool AppUninstaller::DeleteFiles(const std::wstring& dir)
    {
        std::wstring moduleName = Unicode::to_lower(Paths::ExeFileName());
        fs::path path(dir);

        std::list<std::wstring> to_delete;
        if (fs::is_directory(path))
        {
            for (const auto & entry : fs::directory_iterator(path))
            {
                std::wstring p = entry.path();
                if (p == L"." || p == L".." || Unicode::to_lower(p) == moduleName)
                {
                    continue;
                }
                to_delete.push_back(entry.path());
            }
        }
        for (auto& p : to_delete)
        {
            if (fs::is_directory(p))
            {
                fs::remove_all(p);
            }
            else if (!DeleteFileWithRetry(p, 10000))
            {
                return false;
            }
        }
        return true;
    }

    void AppUninstaller::ShowErrorPage(const std::wstring &caption, const std::wstring &text, const std::wstring &icon)
    {
        m_languageButton.Show(false);
        ShowPage(icon.empty() ? Icon_Error : icon,
                 caption,
                 text,
                 Translate(L"closeBtn"), delegate(OnCancel));
        std::error_code error;
        m_logButton.SetText(Translate(L"showLogBtn"));
        m_logButton.Show(!LogManager::Path().empty() && fs::is_regular_file(LogManager::Path(), error));
    }

    void AppUninstaller::UpdateDialogTitle()
    {
        SetWindowText(m_hDialog, Translate(L"uninstallerWindowTitle").c_str());
    }

    void AppUninstaller::PopulateLanguageMenu()
    {
        std::vector<Popup::PopupItem> items;
        for (const auto &locale : Tools::Localization::EnumerateResourceLocales())
        {
            items.emplace_back(
                Unicode::to_upper(locale.code) == Unicode::to_upper(Tools::Localization::GetCurrentLocale())
                    ? L"\xE1D2"
                    : L"\xEA3F",
                locale.language,
                [this, code = locale.code]() { OnSelectLanguage(code); }
            );
        }

        if (!items.empty())
        {
            m_languageButton.SetMenu(items, m_theme.DpiScale(170), TPM_LEFTALIGN);
            m_languageButton.OnChanged = [this]() { m_languageButton.ShowMenu(); };
        }
        m_languageButton.SetText(Unicode::to_upper(Tools::Localization::GetCurrentLocale()).substr(0, 2));
    }

    void AppUninstaller::OnSelectLanguage(const std::wstring &localeCode)
    {
        Tools::Localization::InitializeFromLocales(localeCode);

        PopulateLanguageMenu();
        UpdateDialogTitle();
        ShowWelcomePage();
    }

    void AppUninstaller::Uninstall(UninstallMode mode)
    {
        LogManager::Initialize(Constants::InstallerLogName, LogLevels::Trace, Paths::UserTempPath());
        log.Info("Starting uninstallation, mode %d", static_cast<int>(mode));

        ToolsEx::ScheduledTask::Delete(Constants::AnyFseTaskName);
        ToolsEx::ScheduledTask::Delete(Constants::SystemHelperTaskName);
        const bool serviceStopped = Ally::Services::DisableInjectorService();
        const DWORD serviceError = serviceStopped ? ERROR_SUCCESS : GetLastError();
        const std::wstring processNames = std::wstring(Constants::AnyFseExe) + L";" + Constants::ElevatedExe + L";" + Constants::InjectorExe;
        const bool processesStopped = Process::KillAllByName(processNames);
        if (!serviceStopped || !processesStopped)
            throw Logging::Logger::APIError(serviceStopped ? GetLastError() : serviceError);

        Registry::DeleteValue(Constants::HidListenerAutorunKey, Constants::HidListenerAutorunValue);

        if (mode == UninstallMode::Full)
            AppElevated::RestoreGamingPC();

        if (mode == UninstallMode::Downgrade)
            Registry::WriteString(Constants::GamingHomeAppRegKey, Constants::GamingHomeAppRegValue, Paths::AppUserModelId());

        if (mode == UninstallMode::Downgrade)
            Packages::RemovePackagesByNamePrefix(Constants::HomeAppPackageNamePrefix, Constants::PackagePublisherId);

        // Remove HomeApp registrations before their files in each base package's LocalState.
        if (mode == UninstallMode::Full)
        {
            Packages::RemovePackagesByNamePrefix(Constants::HomeAppPackageNamePrefix, Constants::PackagePublisherId);
            Packages::RemovePackagesByNamePrefix(Constants::PackageNamePrefix, Constants::PackagePublisherId);
            Packages::RemovePackageForAllUsers(Constants::LegacyPackageFamilyName);
        }

        const bool removeDir = DeleteFiles(Paths::InstallPath());

        Registry::DeleteKey(Constants::UninstallAnyFseRegKey);

        // When replacing this version, the installer owns cleanup after this process exits.
        // Never queue deletion of a path that will contain the new version.
        if (mode == UninstallMode::Full)
            AutoDeleteSelf(Tools::Paths::InstallPath(), removeDir);

        log.Info("Uninstallation completed");
        if (mode == UninstallMode::Full)
            LogManager::DeleteLog();
    }

    void AppUninstaller::OnUninstall()
    {
        try
        {
            Uninstall(m_mode);
        }
        catch(const std::exception& e)
        {
            log.Error(e, "Uninstallation failed");
            ShowErrorPage(Translate(L"uninstallationErrorCaption"), Unicode::to_wstring(e.what()));
            return;
        }
        ShowCompletePage();
    }

    bool AppUninstaller::AutoDeleteSelf(const std::wstring& path, bool deleteFolder)
    {
        bool scheduled = true;

        // Windows cannot remove a running executable. Ask Session Manager to
        // delete it during the next boot instead of dropping and hiding a
        // command script in the user's temporary directory.
        if (!MoveFileEx(Paths::ExeFileName().c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT))
        {
            log.Error(log.APIError(), "Unable to schedule the uninstaller for deletion");
            scheduled = false;
        }

        // Delayed operations are processed in registration order, so schedule
        // the now-empty directory after its remaining executable.
        if (deleteFolder &&
            !MoveFileExW(path.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT))
        {
            log.Error(log.APIError(), "Unable to schedule the installation directory for deletion");
            scheduled = false;
        }

        return scheduled;
    }

    void AppUninstaller::OnDone()
    {
        EndDialog(m_hDialog, IDOK);
    }
}
