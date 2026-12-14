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
#include "AppUninstaller.hpp"
#include "Installer/Resource.h"
#include "Logging/LogManager.hpp"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/Process.hpp"
#include "Tools/Window.hpp"
#include "Tools/Localization.hpp"

namespace AnyFSE::Installer
{
    namespace
    {
        constexpr UINT StartUninstallMessage = WM_APP + 1;
    }

    static Logger log = LogManager::GetLogger("Uninstaller");

    INT_PTR AppUninstaller::Show(HINSTANCE hInstance, UninstallMode mode, Pages initialPage)
    {
        m_hInstance = hInstance;
        m_mode = mode;
        m_initialPage = initialPage;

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

        case StartUninstallMessage:
            if (m_initialPage == Progress)
            {
                m_initialPage = None;
                // The posted message can arrive before the modal loop shows the dialog.
                Process::BringWindowToForeground(hwnd, SW_SHOWNORMAL);
                RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
                OnUninstall();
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

        if (m_initialPage == Error)
            ShowPermissionError();
        else if (m_initialPage == Progress)
        {
            ShowProgressPage();
            PostMessage(hwnd, StartUninstallMessage, 0, 0);
        }
        else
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

            // The outer focus frame can cross the description and adjacent controls.
            HWND focused = GetFocus();
            if (focused && GetParent(focused) == m_hDialog)
                m_theme.DrawChildFocus(hdc, child, focused);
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

    void AppUninstaller::UpdateDialogTitle()
    {
        SetWindowText(m_hDialog, Translate(L"uninstallerWindowTitle").c_str());
    }

    void AppUninstaller::OnDone()
    {
        EndDialog(m_hDialog, IDOK);
    }

}
