#include "LauncherProgressDialog.hpp"

#include <algorithm>
#include "Configuration/Config.hpp"
#include "Tools/HomeApp.hpp"
#include "Tools/Icon.hpp"
#include "Tools/Localization.hpp"

namespace AnyFSE::App::AppSettings::Settings
{
    static constexpr UINT_PTR CompletionTimer = 1;
    static constexpr DWORD MinimumProgressDurationMs = 2000;

    void LauncherProgressDialog::Indicator::LoadIcon(const std::wstring &path)
    {
        m_icon.reset(Tools::Icon::LoadBitmapFromIcon(path, m_theme.DpiScale(32)));
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }

    void LauncherProgressDialog::Indicator::DrawButton(HWND hwnd, HDC hdc, RECT rect)
    {
        if (m_icon)
        {
            Gdiplus::Graphics graphics(hdc);
            graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            const int size = m_theme.DpiScale(32);
            graphics.DrawImage(m_icon.get(), Gdiplus::Rect((rect.left + rect.right - size) / 2,
                (rect.top + rect.bottom - size) / 2, size, size));
        }
        // Paint the animated ring last so it always stays above the launcher image.
        Button::DrawButton(hwnd, hdc, rect);
    }

    LauncherProgressDialog::LauncherProgressDialog() : m_spinner(m_theme), m_text(m_theme)
    {
    }

    LauncherProgressDialog::~LauncherProgressDialog()
    {
        if (m_worker.joinable())
            m_worker.join();
    }

    INT_PTR LauncherProgressDialog::Show(HWND settingsDialog, const Configuration::LauncherConfig &launcher)
    {
        GetWindowRect(settingsDialog, &m_settingsBounds);
        m_launcherIconPath = launcher.IconFile;
        m_complete = false;
        m_worker = std::thread([this, launcher]()
        {
            const DWORD started = GetTickCount();
            HomeApp::Register(launcher);
            const DWORD elapsed = GetTickCount() - started;
            if (elapsed < MinimumProgressDurationMs)
                Sleep(MinimumProgressDurationMs - elapsed);
            m_complete = true;
        });
        const INT_PTR result = Dialog::Show(settingsDialog);
        m_worker.join();
        return result;
    }

    BOOL LauncherProgressDialog::OnInitDialog(HWND hwnd)
    {
        // Select the settings window's monitor before Theme reads the dialog DPI.
        SetWindowPos(hwnd, nullptr, (m_settingsBounds.left + m_settingsBounds.right) / 2,
            (m_settingsBounds.top + m_settingsBounds.bottom) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        return Dialog::OnInitDialog(hwnd);
    }

    void LauncherProgressDialog::Create()
    {
        MONITORINFO monitor{sizeof(MONITORINFO)};
        GetMonitorInfo(MonitorFromRect(&m_settingsBounds, MONITOR_DEFAULTTONEAREST), &monitor);
        const SIZE designSize = GetDialogDesignSize();
        const int width = m_theme.DpiScale(designSize.cx);
        const int height = m_theme.DpiScale(designSize.cy);
        const int x = std::clamp((int)((m_settingsBounds.left + m_settingsBounds.right - width) / 2),
            (int)monitor.rcWork.left, (int)(std::max)(monitor.rcWork.left, monitor.rcWork.right - width));
        const int y = std::clamp((int)((m_settingsBounds.top + m_settingsBounds.bottom - height) / 2),
            (int)monitor.rcWork.top, (int)(std::max)(monitor.rcWork.top, monitor.rcWork.bottom - height));
        SetWindowPos(m_hDialog, nullptr, x, y, width, height, SWP_NOZORDER);
        SetWindowText(m_hDialog, Translate(L"settingsConfiguringLauncher").c_str());

        m_spinner.Create(m_hDialog, m_theme.DpiScale(24), m_theme.DpiScale(24), m_theme.DpiScale(56), m_theme.DpiScale(56))
            .SetFlat(true).SetTabStop(false).Enable(false).SetProgressDiameter(48).SetIndeterminateProgress();
        m_spinner.LoadIcon(m_launcherIconPath);
        m_text.Create(m_hDialog, Translate(L"settingsConfiguringLauncher"), m_theme.DpiScale(96), m_theme.DpiScale(28),
            m_theme.DpiScale(264), m_theme.DpiScale(48));
        m_text.Format().SetLineAlignment(Gdiplus::StringAlignmentCenter);
        if (!SetTimer(m_hDialog, CompletionTimer, 30, nullptr))
            EndDialog(m_hDialog, -1);
    }

    INT_PTR LauncherProgressDialog::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (msg == WM_CLOSE || (msg == WM_COMMAND && (LOWORD(wParam) == IDCANCEL || LOWORD(wParam) == IDOK)))
            return TRUE;
        if (msg == WM_TIMER && wParam == CompletionTimer)
        {
            if (m_complete)
            {
                KillTimer(hwnd, CompletionTimer);
                m_spinner.ClearProgress();
                EndDialog(hwnd, IDOK);
            }
            return TRUE;
        }
        return Dialog::InstanceDialogProc(hwnd, msg, wParam, lParam);
    }
}
