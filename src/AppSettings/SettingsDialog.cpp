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

#include "SettingsDialog.hpp"
#include "LauncherProgressDialog.hpp"
#include "Resource.h"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <utility>
#include "Logging/LogManager.hpp"
#include "Configuration/Config.hpp"
#include "Configuration/EscalationProtection.hpp"
#include "FluentDesign/Theme.hpp"
#include "FluentDesign/MessageDialog.hpp"
#include "FluentDesign/Popup.hpp"
#include "FluentDesign/Align.hpp"
#include "Tools/List.hpp"
#include "Tools/Unicode.hpp"
#include "App/Constants.hpp"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/Window.hpp"
#include "Tools/Process.hpp"
#include "Tools/Localization.hpp"
#include "Tools/Icon.hpp"
#include "Ally/Ally.hpp"

#define byte ::byte

#include "Tools/GdiPlus.hpp"


namespace AnyFSE::App::AppSettings::Settings
{
    static Logger log = LogManager::GetLogger("Settings");

    namespace
    {
        constexpr int ApprovalButtonWidth = 190;
    }

    SettingsDialog::ApprovalButton::~ApprovalButton()
    {
        if (m_shield) DestroyIcon(m_shield);
    }

    void SettingsDialog::ApprovalButton::DrawButton(HWND hwnd, HDC hdc, RECT rect)
    {
        Button::DrawButton(hwnd, hdc, rect);
        const int size = m_theme.DpiScale(20);
        if (size != m_iconSize)
        {
            if (m_shield) DestroyIcon(m_shield);
            m_shield = Icon::LoadIcon(App::Constants::ShieldIconPath, size);
            m_iconSize = size;
        }
        HGDIOBJ previousFont = SelectObject(hdc, m_theme.GetFont_Text());
        const std::wstring text = Translate(L"escalatedRequireApproval");
        SIZE textSize{};
        GetTextExtentPoint32(hdc, text.c_str(), (int)text.size(), &textSize);
        const int gap = m_theme.DpiScale(6);
        const int left = rect.left + (rect.right - rect.left - size - gap - textSize.cx) / 2;
        if (m_shield)
            DrawIconEx(hdc, left, (rect.bottom - size) / 2, m_shield, size, size, 0, nullptr, DI_NORMAL);
        RECT textRect = rect;
        textRect.left = left + size + gap;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, m_theme.GetColorRef(IsWindowEnabled(hwnd) ? Theme::Text : Theme::TextDisabled));
        DrawText(hdc, text.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, previousFont);
    }

    INT_PTR SettingsDialog::Show(HINSTANCE hInstance, bool registerHomeApp)
    {
        m_registerHomeApp = registerHomeApp;
        WNDCLASSEX wc = {0};
        wc.cbSize = sizeof(WNDCLASSEX);
        wc.lpfnWndProc = DefDlgProc;  // Use DefDlgProc for dialog classes!
        wc.hInstance = hInstance;
        wc.hIcon = ::LoadIcon(hInstance, MAKEINTRESOURCE(IDI_ICON));
        wc.hIconSm = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_ICON), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = DialogClassName;
        wc.cbWndExtra = DLGWINDOWEXTRA;  // CRITICAL for dialogs!

        ATOM atom = RegisterClassEx(&wc);

        size_t size = sizeof(DLGTEMPLATE) + sizeof(WORD) * 103; // menu, class, title
        HGLOBAL hGlobal = GlobalAlloc(GHND, size);
        if (!hGlobal)
        {
            return -1;
        }

        LPDLGTEMPLATE dlgTemplate = (LPDLGTEMPLATE)GlobalLock(hGlobal);
        if (!dlgTemplate)
        {
            return -1;
        }

        dlgTemplate->style = WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME;
        dlgTemplate->dwExtendedStyle = WS_EX_WINDOWEDGE | WS_EX_COMPOSITED;
        dlgTemplate->cdit = 0;  // No controls
        dlgTemplate->x = 0;
        dlgTemplate->y = 0;
        dlgTemplate->cx = 0;
        dlgTemplate->cy = 0;

        // No menu, class, or title
        WORD* ptr = (WORD*)(dlgTemplate + 1);
        *ptr++ = 0; // No menu

        wcscpy_s((wchar_t*)ptr, wcslen(DialogClassName) + 1, DialogClassName);
        ptr += wcslen(DialogClassName) + 1;  // Move past string + null terminator
        *ptr++ = 0; // No title

        GlobalUnlock(hGlobal);
        INT_PTR res = DialogBoxIndirectParam(hInstance, dlgTemplate, NULL, DialogProc, (LPARAM)this);
        DWORD err = GetLastError();
        GlobalFree(hGlobal);
        if (res == -1)
        {
            log.Error(log.APIError(),"Cant create settings dialog)");
        }
        return res;
    }

    void SettingsDialog::CenterDialog(HWND hwnd)
    {
        int screenWidth = GetSystemMetrics(SM_CXSCREEN);
        int screenHeight = GetSystemMetrics(SM_CYSCREEN);

        int cx = m_theme.DpiScale(700);
        int cy = m_theme.DpiScale(600);

        // Calculate center position
        int x = (screenWidth - cx) / 2;
        int y = (screenHeight - cy) / 2;

        // Move dialog to center
        SetWindowPos(hwnd, HWND_TOP, x, y, cx, cy, 0);
    }

    void SettingsDialog::StoreWindowPlacement()
    {
        WINDOWPLACEMENT wp{sizeof(WINDOWPLACEMENT)};
        GetWindowPlacement(m_hDialog, &wp);
        wp.rcNormalPosition;
        Config::SaveWindowPlacement(wp.showCmd, m_theme.DpiUnscale(wp.rcNormalPosition));
    }

    void SettingsDialog::RestoreWindowPlacement()
    {
        WINDOWPLACEMENT wp{sizeof(WINDOWPLACEMENT)};
        wp.showCmd = Config::LoadWindowPlacement(&wp.rcNormalPosition);

        if (!wp.showCmd)
        {
            return CenterDialog(m_hDialog);
        }

        if (wp.showCmd != SW_MAXIMIZE)
        {
            wp.showCmd = SW_NORMAL;
        }

        wp.rcNormalPosition = m_theme.DpiScale(wp.rcNormalPosition);
        SetWindowPlacement(m_hDialog, &wp);
    }

    // Static dialog procedure - routes to instance method
    INT_PTR CALLBACK SettingsDialog::DialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        SettingsDialog *This = nullptr;

        if (msg == WM_INITDIALOG)
        {
            // Store 'this' pointer in window user data
            This = (SettingsDialog *)lParam;
            SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)This);
            This->m_hDialog = hwnd;
        }
        else
        {
            // Get 'this' pointer from window user data
            This = (SettingsDialog *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
        }

        if (This)
        {
            return This->InstanceDialogProc(hwnd, msg, wParam, lParam);
        }

        return FALSE;
    }

    // Instance dialog procedure - has access to all member variables
    INT_PTR SettingsDialog::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_INITDIALOG:
            {   // To enable immersive dark mode (for a dark title bar)

                m_theme.AttachDlg(hwnd);
                SendMessage(hwnd, WM_SETICON, ICON_BIG, GetClassLongPtr(hwnd, GCLP_HICON));
                SendMessage(hwnd, WM_SETICON, ICON_SMALL, GetClassLongPtr(hwnd, GCLP_HICONSM));
                SetWindowText(hwnd, Translate(L"settingsMainWindowTitle").c_str());
                OnInitDialog(hwnd);
                RestoreWindowPlacement();
                RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
                Process::BringWindowToForeground(m_hDialog);
            }
            return TRUE;

        case WM_DESTROY:
            if (m_gamepadListener)
            {
                m_gamepadListener->Stop();
                m_gamepadListener.reset();
            }
            StoreWindowPlacement();
            return FALSE;

        case WM_KEYDOWN:
            if (   wParam == VK_LEFT
                || wParam == VK_UP
                || wParam == VK_RIGHT
                || wParam == VK_DOWN
                || wParam == VK_TAB
            )
            {
                //This->m_isKeyboardFocus = true;
                if (wParam == VK_TAB && (GetKeyState(VK_SHIFT) & 0x8000))
                {
                    m_theme.KeyboardNavigate(VK_PRIOR);
                }
                else if (wParam == VK_TAB)
                {
                    m_theme.KeyboardNavigate(VK_NEXT);
                }
                else
                {
                    m_theme.KeyboardNavigate((WORD)wParam);
                }
                return FALSE;
            }
            return TRUE;

        case WM_NCCALCSIZE:
            {
                NCCALCSIZE_PARAMS* sz = reinterpret_cast< NCCALCSIZE_PARAMS* >( lParam );
                InflateRect(&sz->rgrc[0], -1, -1);
                SetWindowLong(m_hDialog, DWLP_MSGRESULT, 0);
            }
            return TRUE;

        case WM_NCHITTEST:
            {
                LONG hit = (LONG)DefWindowProc(hwnd, WM_NCHITTEST, wParam, lParam);
                // Get mouse position
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                ScreenToClient(hwnd, &pt);

                // Get client rect
                RECT clientRect;
                GetClientRect(hwnd, &clientRect);
                if (!Window::MouseInClientRect(hwnd, NULL, m_theme.DpiScale(5)))
                {
                    SetWindowLong(m_hDialog, DWLP_MSGRESULT, HTCLIENT);
                    return TRUE;
                }

                int sizeBorder = m_theme.DpiScale(5);
                bool bottom = (pt.y > clientRect.bottom - sizeBorder);
                bool top = (pt.y < sizeBorder);
                int captionHeight = m_theme.DpiScale(GetSystemMetrics(SM_CYCAPTION));
                // If mouse is in top-right area where buttons are, treat as client
                if (pt.y < captionHeight && !top)
                {
                    SetWindowLong(m_hDialog, DWLP_MSGRESULT, HTCAPTION);
                    return TRUE;
                }

                if (pt.x < sizeBorder)
                {
                    hit = bottom ? HTBOTTOMLEFT : top ? HTTOPLEFT : HTLEFT;
                }
                else if (pt.x > clientRect.right - sizeBorder)
                {
                    hit = bottom ? HTBOTTOMRIGHT : top ? HTTOPRIGHT : HTRIGHT;
                }
                else if (bottom)
                {
                    hit = HTBOTTOM;
                }
                else if (top)
                {
                    hit = HTTOP;
                }

                SetWindowLong(m_hDialog, DWLP_MSGRESULT, hit);

            }
            return TRUE;
        case WM_NCACTIVATE:
            {
                BOOL bActive = (BOOL)wParam;
                if (!bActive && lParam != -1)
                {
                    HWND nextActive = (HWND)lParam;
                    bActive = nextActive && (IsChild(m_hDialog, nextActive) || GetAncestor(nextActive, GA_ROOTOWNER) == m_hDialog);
                }
                m_captionMinimizeButton.SetColors(bActive ? Theme::Colors::Text : Theme::Colors::TextInactiveHeader);
                m_captionMaximizeButton.SetColors(bActive ? Theme::Colors::Text : Theme::Colors::TextInactiveHeader);
                m_captionCloseButton.SetColors(bActive ? Theme::Colors::Text : Theme::Colors::TextInactiveHeader);
                SetWindowLongPtr(hwnd, DWLP_MSGRESULT, DefWindowProc(hwnd, msg, bActive, lParam));
            }
            return TRUE;

        case WM_UPDATE_NOTIFICATION:
            OnUpdateNotification();
            return TRUE;

        case WM_SIZE:
            UpdateLayout();
            if (wParam == SIZE_RESTORED || wParam == SIZE_MAXIMIZED)
            {
                UpdateMaximizeButtonIcon();
            }
            RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            return TRUE;

        case WM_GETMINMAXINFO:
            {
                MINMAXINFO* pMMI = (MINMAXINFO*)lParam;
                pMMI->ptMinTrackSize.x = m_theme.DpiScale(670);
                pMMI->ptMinTrackSize.y = m_theme.DpiScale(400);
            }
            return TRUE;

        case WM_MOUSEWHEEL:
            {
                return m_scrollView.OnMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
            }
            break;

        case WM_ERASEBKGND:
            SetWindowLong(m_hDialog, DWLP_MSGRESULT, 0);
            return TRUE;
        case WM_NOTIFY:
            {
                LPNMHDR notification = (LPNMHDR)lParam;
                if (notification->code == NM_SETFOCUS)
                {
                    RECT clientRect;
                    HWND hFocused = notification->hwndFrom;
                    for (HWND parent = GetParent(hFocused); parent; parent = GetParent(parent))
                    {
                        if (parent == m_scrollView.GetHwnd())
                        {
                            GetClientRect(notification->hwndFrom, &clientRect);
                            MapWindowPoints(notification->hwndFrom, m_scrollView.GetHwnd(), (LPPOINT)&clientRect, 2);
                            OffsetRect(&clientRect, 0, m_scrollView.GetScrollPos());
                            m_scrollView.EnsureVisible(clientRect);
                            break;
                        }
                    }

                }
            }

            return FALSE;

        case WM_PAINT:
        case WM_PRINTCLIENT:
            {
                FluentDesign::DoubleBuferedPaint paint(hwnd, msg == WM_PRINTCLIENT ? (HDC)wParam : nullptr);
                HBRUSH back = CreateSolidBrush(m_theme.GetColorRef(FluentDesign::Theme::Colors::Dialog));
                RECT r = paint.ClientRect();
                FillRect(paint.MemDC(), &r, back);
                DeleteObject(back);

                GetDialogCenteredRect(m_theme, m_hDialog, &r);
                r.left += m_theme.DpiScale(Layout::MarginLeft);
                r.top += m_theme.DpiScale(Layout::CaptionHeight);

                std::wstring text1 = Translate(L"settingsAppTitle");

                SetBkMode(paint.MemDC(), TRANSPARENT);
                HGDIOBJ oldFont = SelectFont(paint.MemDC(), m_theme.GetFont_Title());
                ::DrawText(paint.MemDC(), text1.c_str(), -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOCLIP | DT_CALCRECT);

                m_breadCrumbRect = r;

                SetTextColor(paint.MemDC(), m_theme.GetColorRef(
                    m_pageName.empty()  ? FluentDesign::Theme::Colors::Breadcrumb
                    : m_buttonPressed   ? FluentDesign::Theme::Colors::BreadcrumbLinkPressed
                    : m_buttonMouseOver ? FluentDesign::Theme::Colors::BreadcrumbLinkHover
                    : FluentDesign::Theme::Colors::BreadcrumbLink
                ));

                ::DrawText(paint.MemDC(), text1.c_str(), -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOCLIP);

                if (!m_pageName.empty())
                {
                    r.left = r.right;
                    r.right = paint.ClientRect().right;
                    wchar_t *chevron = L"  \xE00F  ";
                    SetTextColor(paint.MemDC(), m_theme.GetColorRef(FluentDesign::Theme::Colors::Text));
                    SelectFont(paint.MemDC(), m_theme.GetFont_GlyphNormal());
                    ::DrawText(paint.MemDC(), chevron, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_CALCRECT);

                    r.top = m_breadCrumbRect.top + m_theme.DpiScale(8);
                    r.bottom = m_breadCrumbRect.bottom;
                    ::DrawText(paint.MemDC(), chevron, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);

                    r.top = m_breadCrumbRect.top;
                    r.bottom = m_breadCrumbRect.bottom;
                    r.left = r.right;
                    r.right = paint.ClientRect().right - m_theme.DpiScale(Layout::MarginRight);
                    SelectFont(paint.MemDC(), m_theme.GetFont_Title());
                    ::DrawText(paint.MemDC(), m_pageName.c_str(), -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
                }

                HWND hFocused = GetFocus();
                if (hFocused && (GetParent(hFocused) == m_hDialog))
                {
                    m_theme.DrawChildFocus(paint.MemDC(), m_hDialog, hFocused);
                }

                SelectObject(paint.MemDC(), oldFont);
            }
            return msg == WM_PRINTCLIENT ? TRUE : FALSE;

        case WM_PRINT:
            SetWindowLongPtr(hwnd, DWLP_MSGRESULT, DefWindowProc(hwnd, msg, wParam, lParam));
            return TRUE;
        case WM_DPICHANGED:
            UpdateDpiLayout();
            break;

        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
            case IDOK:
                OnOk();
                EndDialog(hwnd, IDOK);
                return TRUE;
            case IDCANCEL:
                OnEsc();
                return TRUE;
            case IDABORT:
                EndDialog(hwnd, IDABORT);
                return TRUE;
            }
            break;

        case WM_MOUSEMOVE:
            if (!m_pageName.empty() && !m_buttonMouseOver && Window::MouseInClientRect(m_hDialog, &m_breadCrumbRect))
            {
                m_buttonMouseOver = true;
                InvalidateRect(m_hDialog, &m_breadCrumbRect, TRUE);

                // Track mouse leave
                TRACKMOUSEEVENT tme = {sizeof(TRACKMOUSEEVENT)};
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = m_hDialog;
                TrackMouseEvent(&tme);
            }
            break;

        case WM_MOUSELEAVE:
            m_buttonMouseOver = false;
            InvalidateRect(m_hDialog, &m_breadCrumbRect, TRUE);
            break;

        case WM_LBUTTONDOWN:
            if (!m_pageName.empty() && !m_buttonPressed && Window::MouseInClientRect(m_hDialog, &m_breadCrumbRect))
            {
                m_buttonPressed = true;
                InvalidateRect(m_hDialog, &m_breadCrumbRect, TRUE);
                SetCapture(m_hDialog);
            }
            break;

        case WM_LBUTTONUP:
            if (m_buttonPressed && Window::MouseInClientRect(m_hDialog, &m_breadCrumbRect))
            {
                OpenSettingsPage();
            }
            m_buttonPressed = false;
            InvalidateRect(m_hDialog, &m_breadCrumbRect, TRUE);
            ReleaseCapture();
            break;
        }

        return FALSE;
    }

    BOOL SettingsDialog::GetDialogClientRect(Theme &theme, HWND hDialog, RECT *prc)
    {
        GetClientRect(hDialog, prc);

        if ( (GetWindowLong(hDialog, GWL_STYLE) & WS_MAXIMIZE))
        {
            InflateRect(prc, -theme.DpiScale(5), -theme.DpiScale(5));
        }
        else
        {
            prc->top = -1;
        }
        return S_OK;
    }

    BOOL SettingsDialog::GetDialogCenteredRect(Theme &theme, HWND hDialog, RECT *prc)
    {
        GetClientRect(hDialog, prc);
        int width = min(theme.DpiScale(Layout::MaxWidth), prc->right - prc->left);
        prc->left = (prc->right - prc->left - width) / 2;
        prc->right = prc->left + width;
        return S_OK;
    }

    FluentDesign::SettingsLine& SettingsDialog::AddSettingsLine(
        std::list<SettingsLine>& page,
        ULONG &top, const std::wstring& name, const std::wstring& desc,
        int height, int padding, int contentMargin, int contentWidth, int contentHeight )
    {
        RECT rect;
        GetDialogCenteredRect(m_theme, m_hDialog, &rect);
        int width = rect.right - rect.left
            - m_theme.DpiScale(Layout::MarginLeft - Layout::Border)
            - m_theme.DpiScale(Layout::MarginRight - Layout::Border);


        page.emplace_back(
            m_theme, m_hScrollView, name, desc,
            m_theme.DpiScale(Layout::MarginLeft - Layout::Border ),
            top, width,
            m_theme.DpiScale(height),
            padding
        );

        top += m_theme.DpiScale(height + padding);
        if (contentMargin)
        {
            page.back().SetLeftMargin(contentMargin);
        }

        return page.back();
    }

    void SettingsDialog::SwitchActivePage(const std::wstring& pageName, std::list<SettingsLine> * pPageList, bool back)
    {
        m_pageName = pageName;

        if (!pPageList || pPageList == m_pActivePageList)
        {
            return;
        }

        if (m_pActivePageList)
            m_pageScrollPositions[m_pActivePageList] = m_theme.DpiUnscale(m_scrollView.GetScrollPos());

        int scrollPos = m_theme.DpiScale(m_pageScrollPositions[pPageList]);
        int invert = back ? -1 : 1;

        RECT scrollRect;
        GetClientRect(m_hScrollView, &scrollRect);
        int width = scrollRect.right - scrollRect.left;

        for (auto& line: *pPageList)
        {
            Window::MoveWindow(line.GetHWnd(), width * invert, 0, FALSE);
            if (!line.IsNested())
            {
                ShowWindow(line.GetHWnd(), SW_SHOW);
                line.UpdateLayout();
            }
        }

        RedrawWindow(m_hDialog, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);

        std::vector<std::pair<HWND, RECT>> rows;
        for (auto* page : {m_pActivePageList, pPageList})
        {
            if (!page)
                continue;
            for (auto& line : *page)
            {
                RECT rect;
                Window::GetChildRect(line.GetHWnd(), &rect);
                rows.emplace_back(line.GetHWnd(), rect);
            }
        }

        constexpr auto transitionDuration = std::chrono::milliseconds(150);
        constexpr UINT moveFlags = SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE;
        const auto start = std::chrono::steady_clock::now();
        int previousOffset = 0;
        for (;;)
        {
            const auto elapsed = std::chrono::steady_clock::now() - start;
            const float elapsedMs = std::chrono::duration<float, std::milli>(elapsed).count();
            const float progress = min(1.0f, elapsedMs / transitionDuration.count());
            const int offset = -(int)(width * progress) * invert;
            if (offset != previousOffset)
            {
                HDWP positions = rows.empty() ? NULL : BeginDeferWindowPos((int)rows.size());
                for (const auto& row : rows)
                {
                    if (!positions)
                        break;
                    positions = DeferWindowPos(positions, row.first, NULL, row.second.left + offset, row.second.top, 0, 0, moveFlags);
                }
                if (!positions || !EndDeferWindowPos(positions))
                {
                    for (const auto& row : rows)
                        SetWindowPos(row.first, NULL, row.second.left + offset, row.second.top, 0, 0, moveFlags);
                }

                // Preserve valid pixels while moving; repaint only areas invalidated by Windows.
                RedrawWindow(m_hScrollView, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);
                previousOffset = offset;
            }
            if (progress >= 1.0f)
                break;
            Sleep(5);
        }
        if (m_pActivePageList)
        {
            for (auto& line : *m_pActivePageList)
            {
                ShowWindow(line.GetHWnd(), SW_HIDE);
                Window::MoveWindow(line.GetHWnd(), width * invert, 0, FALSE);
            }
        }
        m_pActivePageList = pPageList;
        UpdateLayout();
        m_captionBackButton.Enable(m_pActivePageList != &m_settingPageList);
        if (back && !pPageList->empty())
            m_theme.SwapFocus(pPageList->front().GetHWnd());
        m_scrollView.ScrollTo(scrollPos);
        RedrawWindow(m_hDialog, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    }

    void SettingsDialog::UpdateDpiLayout()
    {
        UpdateLayout();
    }

    void SettingsDialog::UpdateLine(SettingsLine * line)
    {
        UpdateLayout();
        RECT rc;
        Window::GetChildRect(line->GetHWnd(), &rc);
        OffsetRect(&rc, 0, m_scrollView.GetScrollPos());
        rc.bottom = rc.top + line->GetTotalHeight();

        m_scrollView.EnsureVisible(rc);
    }

    void SettingsDialog::UpdateLayout()
    {
        if (m_updatingLayout)
            return;
        m_updatingLayout = true;

        // Keep the previous composed frame until all controls have their final bounds.
        // WM_SETREDRAW also changes WS_VISIBLE, so leave an initially hidden dialog hidden.
        const bool suspendRedraw = (GetWindowLong(m_hDialog, GWL_STYLE) & WS_VISIBLE) != 0;
        if (suspendRedraw)
            SendMessage(m_hDialog, WM_SETREDRAW, FALSE, 0);

        m_theme.ReflowChilds(m_hDialog);

        for (auto &page: m_pages)
        {
            if (&(page->GetSettingsLines()) != m_pActivePageList)
            {
                for (auto& line: page->GetSettingsLines())
                {
                    ShowWindow(line.GetHWnd(), SW_HIDE);
                }
            }
        }

        RECT rect;
        GetDialogCenteredRect(m_theme, m_hDialog, &rect);
        int width = rect.right - rect.left
            - m_theme.DpiScale(Layout::MarginLeft)
            - m_theme.DpiScale(Layout::MarginRight);

        int left = rect.left + m_theme.DpiScale(Layout::MarginLeft);

        ULONG top = -m_scrollView.GetScrollPos();
        if (m_pActivePageList)
        {
            for(auto& line : *m_pActivePageList)
            {
                if (!line.IsNested())
                {
                    ShowWindow(line.GetHWnd(), line.IsVisible() ? SW_SHOW : SW_HIDE);
                    ::MoveWindow(line.GetHWnd(), left, top, width, m_theme.DpiScale(line.GetDesignHeight()), FALSE);
                    line.UpdateLayout();
                    top += line.GetTotalHeight();
                }
            }
        }

        m_scrollView.SetContentHeight(top + m_scrollView.GetScrollPos());

        if (suspendRedraw)
            SendMessage(m_hDialog, WM_SETREDRAW, TRUE, 0);
        m_updatingLayout = false;
        RedrawWindow(m_hDialog, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }

    HWND SettingsDialog::GetMainWindow()
    {
        return FindWindow(App::Constants::SplashWindowClass, NULL);
    }

    void SettingsDialog::AddCaptionButtons()
    {
        m_captionStatic
            .SetAnchor(Align::TopLeft(), GetDialogClientRect)
            .Create(m_hDialog, Layout::BackButtonMargin * 2 + Layout::BackButtonSize, Layout::BackButtonMargin, 200, Layout::BackButtonSize - 4);
        m_captionStatic.Format().SetLineAlignment(Gdiplus::StringAlignment::StringAlignmentCenter);
        m_captionStatic.SetText(Translate(L"settingsCaption"));

        m_captionBackButton
            .SetAnchor(Align::TopLeft(), GetDialogClientRect)
            .Create(m_hDialog, Layout::BackButtonMargin, Layout::BackButtonMargin, Layout::BackButtonSize, Layout::BackButtonSize)
            .SetIcon(L"\xE64E")
            .SetFlat(true)
            .Enable(false)
            .OnChanged += delegate(OpenSettingsPage);

       m_captionMinimizeButton
            .SetAnchor(Align::TopRight(), GetDialogClientRect)
            .Create(m_hDialog, -Layout::CaptionButtonWidth * 3, 0, Layout::CaptionButtonWidth, Layout::CaptionHeight)
            .SetTabStop(false)
            .SetIcon(L"\xE921", true)
            .SetFlat(true)
            .SetSquare(true)
            .OnChanged += delegate(OnMinimize);

        m_captionMaximizeButton
            .SetAnchor(Align::TopRight(), GetDialogClientRect)
            .Create(m_hDialog, -Layout::CaptionButtonWidth * 2, 0, Layout::CaptionButtonWidth, Layout::CaptionHeight)
            .SetTabStop(false)
            .SetFlat(true)
            .SetSquare(true)
            .OnChanged += delegate(OnMaximize);

        UpdateMaximizeButtonIcon();

        m_captionCloseButton
            .SetAnchor(Align::TopRight(), GetDialogClientRect)
            .Create(m_hDialog, -Layout::CaptionButtonWidth, 0, Layout::CaptionButtonWidth, Layout::CaptionHeight)
            .SetTabStop(false)
            .SetIcon(L"\xE8BB", true)
            .SetFlat(true)
            .SetSquare(true)
            .SetColors(
                Theme::Colors::Default, Theme::Colors::Default,
                Theme::Colors::Default, Theme::Colors::CloseButtonHover,
                Theme::Colors::Default, Theme::Colors::CloseButtonPressed)
            .OnChanged += delegate(OnClose);
    }

    void SettingsDialog::AddScrollPanel()
    {
        m_hScrollView = m_scrollView
            .SetAnchor(Align::Client(), GetDialogClientRect)
            .Create(m_hDialog,
                Layout::Border,
                Layout::MarginTop + GetSystemMetrics(SM_CYCAPTION),
                - Layout::Border,
                - Layout::MarginBottom - Layout::ButtonHeight - Layout::ButtonPadding
        );
    }

    void SettingsDialog::AddFooterButtons()
    {
        AddUpdateControls();
        AddLanguageButton();
        const std::wstring approvalText = Translate(L"escalatedRequireApproval");
        HDC hdc = GetDC(m_hDialog);
        HGDIOBJ previousFont = SelectObject(hdc, m_theme.GetFont_Text());
        SIZE textSize{};
        GetTextExtentPoint32(hdc, approvalText.c_str(), (int)approvalText.size(), &textSize);
        SelectObject(hdc, previousFont);
        ReleaseDC(m_hDialog, hdc);
        const int approvalWidth = (std::max)(ApprovalButtonWidth, m_theme.DpiUnscale((int)textSize.cx) + 50);
        m_approvalButton.SetAnchor(Align::BottomRight(), GetDialogCenteredRect)
            .Create(m_hDialog,
                -Layout::MarginRight - Layout::UpdateHeight * 2 - Layout::ButtonPadding - approvalWidth,
                -Layout::MarginBottom - Layout::UpdateHeight,
                approvalWidth, Layout::UpdateHeight)
            .SetFlat(true)
            .Show(false)
            .OnChanged += delegate(OnApproval);
        SetWindowText(m_approvalButton.GetHwnd(), approvalText.c_str());
#if 0
        m_okButton
            .SetAnchor(Align::BottomRight(), GetDialogCenteredRect)
            .Create(m_hDialog,
                - Layout::OKWidth - Layout::ButtonPadding - Layout::CloseWidth -  Layout::MarginRight,
                - Layout::MarginBottom - Layout::ButtonHeight,
                Layout::OKWidth,
                Layout::ButtonHeight)
            .SetText(L"Save")
            .OnChanged += delegate(OnOk);

        m_closeButton
            .SetAnchor(Align::BottomRight(), GetDialogCenteredRect)
            .Create(m_hDialog,
                - Layout::CloseWidth - Layout::MarginRight,
                - Layout::MarginBottom - Layout::ButtonHeight,
                Layout::CloseWidth,
                Layout::ButtonHeight)
            .SetText(L"Discard and Close")
            .OnChanged += delegate(OnClose);
#endif
    }

    void SettingsDialog::OnInitDialog(HWND hwnd)
    {
        RefreshLocalizedCaption();
        AddCaptionButtons();
        AddScrollPanel();
        AddFooterButtons();

        ULONG top = 0;
        for (auto& page: m_pages)
        {
            page->AddPage(m_settingPageList, top);
            page->LoadControls();
        }

        m_pActivePageList = &m_settingPageList;
        UpdateLayout();

        // Initialize gamepad input listener
        m_gamepadListener = std::make_unique<GamepadInputListener>(hwnd);
        m_gamepadListener->Start();
    }

    void SettingsDialog::OnOk()
    {
        if (!SaveSettings()) return;
        if (m_registerHomeApp && !Config::Launcher.Name.empty() && !Config::Launcher.IconFile.empty())
        {
            LauncherProgressDialog().Show(m_hDialog, Config::Launcher);
            m_registerHomeApp = false;
        }
        EndDialog(m_hDialog, IDOK);
    }

    void SettingsDialog::OnEsc()
    {
        if (IsWindowEnabled(m_captionBackButton.GetHwnd()))
        {
            m_captionBackButton.OnChanged.Notify();
        }
        else
        {
            m_captionCloseButton.OnChanged.Notify();
        }
    }


    void SettingsDialog::OnMinimize()
    {
        ShowWindow(m_hDialog, SW_MINIMIZE);
    }

    void SettingsDialog::OnMaximize()
    {
        ShowWindow(m_hDialog, (GetWindowLong(m_hDialog, GWL_STYLE) & WS_MAXIMIZE) ? SW_RESTORE : SW_MAXIMIZE);
        UpdateMaximizeButtonIcon();
    }

    void SettingsDialog::UpdateMaximizeButtonIcon()
    {
        m_captionMaximizeButton.SetIcon(
            (GetWindowLong(m_hDialog, GWL_STYLE) & WS_MAXIMIZE) ? L"\xE923" : L"\xE922", true);
    }

    void SettingsDialog::OnClose()
    {
        OnOk();
    }

    void SettingsDialog::SaveControls()
    {
        const std::wstring launcherName = Config::Launcher.Name;
        const std::wstring launcherPath = Config::Launcher.StartCommand;
        for (Page::SettingsPage* page : m_pages)
        {
            page->SaveControls();
        }

        m_registerHomeApp = m_registerHomeApp || launcherName != Config::Launcher.Name || launcherPath != Config::Launcher.StartCommand;
    }

    bool SettingsDialog::SaveSettings()
    {
        if (!ResolveApproval()) return false;
        SaveControls();

        const EscalationProtection::Action action = EscalationProtection::GetRequiredAction();

        if (action == EscalationProtection::Action::Approve
            && FluentDesign::MessageDialog().Show(
                m_hDialog,
                App::Constants::ShieldIconPath,
                Translate(L"escalatedCaption"),
                Translate(L"escalatedConfirm"),
                Translate(L"approveBtn"),
                Translate(L"cancelBtn")
            ) != IDOK)
        {
            return false;
        }

        if (!EscalationProtection::Save(m_hDialog, action))
            return false;
        for (Page::SettingsPage* page : m_pages)
            page->ApplySettings();
        Ally::EnableACSEInjector(Config::AllyHidEnable);

        if (!Ally::UpdateBackground())
            Ally::EnsureBackground();
        return true;
    }

    void SettingsDialog::UpdateApproval()
    {
        if (m_approvalButton.GetHwnd())
        {
            const bool required = std::any_of(m_pages.begin(), m_pages.end(),
                [](Page::SettingsPage *page) { return page->ApprovalRequired(); });
            m_approvalButton.Show(required);
        }
    }

    void SettingsDialog::OnApproval()
    {
        ResolveApproval();
    }

    bool SettingsDialog::ResolveApproval()
    {
        std::vector<Page::SettingsPage *> pending;
        for (Page::SettingsPage *page : m_pages)
            if (page->ApprovalRequired()) pending.push_back(page);
        if (pending.empty()) return true;
        const INT_PTR result = MessageDialog().Show(m_hDialog, App::Constants::ShieldIconPath,
            Translate(L"escalatedCaption"), Translate(L"escalatedConfirm"),
            Translate(L"approveBtn"), Translate(L"escalatedRevert"));
        if (result == IDNO)
        {
            for (Page::SettingsPage *page : pending) page->RevertApproval();
            RedrawWindow(m_hDialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            return false;
        }
        if (result != IDOK) return false;

        const bool previousAsAdmin = Config::AsAdmin;
        const bool previousCustomSettings = Config::CustomSettings;
        const LauncherConfig previousLauncher = Config::Launcher;
        const std::list<StartupApp> previousStartupApps = Config::StartupApps;
        for (Page::SettingsPage *page : pending) page->SaveApprovalControls();
        if (!EscalationProtection::Save(m_hDialog, EscalationProtection::GetRequiredAction()))
        {
            Config::AsAdmin = previousAsAdmin;
            Config::CustomSettings = previousCustomSettings;
            Config::Launcher = previousLauncher;
            Config::StartupApps = previousStartupApps;
            Config::Save();
            return false;
        }
        m_registerHomeApp = m_registerHomeApp || previousLauncher.Name != Config::Launcher.Name
            || previousLauncher.StartCommand != Config::Launcher.StartCommand;
        for (Page::SettingsPage *page : pending) page->AcceptApproval();
        return true;
    }

    void SettingsDialog::OpenSettingsPage()
    {
        SwitchActivePage(L"", &m_settingPageList, true);
    }

    void SettingsDialog::RefreshLocalizedCaption()
    {
        SetWindowText(m_hDialog, Translate(L"settingsMainWindowTitle").c_str());
    }

    void SettingsDialog::AddLanguageButton()
    {
        m_languageButton
            .SetAnchor(Align::BottomRight(), GetDialogCenteredRect)
            .Create(m_hDialog,
                -Layout::MarginRight - Layout::UpdateHeight * 2,
                -Layout::MarginBottom - Layout::UpdateHeight,
                Layout::UpdateHeight * 2,
                Layout::UpdateHeight)
            .SetIcon(L"\xE164")
            .SetFlat(true);
        PopulateLanguageMenu();
    }

    void SettingsDialog::PopulateLanguageMenu()
    {
        std::vector<Popup::PopupItem> items;
        for (const auto &locale : Tools::Localization::EnumerateLocales())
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


    void SettingsDialog::OnSelectLanguage(const std::wstring &localeCode)
    {
        SaveControls();
        Config::Locale = localeCode;
        Config::Save();
        Tools::Localization::Initialize(localeCode);
        EndDialog(m_hDialog, IDRETRY);
    }

    int ShowSettings(HINSTANCE hInstance)
    {
        HWND hDialogWnd = FindWindow(SettingsDialog::DialogClassName, NULL);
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

        AnyFSE::Logging::LogManager::Initialize("AnyFSE.UI", Config::LogLevel, Config::LogPath);

        bool registerHomeApp = false;
        LauncherConfig launcher;
        launcher.Type = LauncherType::Unknown;
        int result = 0;
        do
        {
            SettingsDialog dialog(launcher);
            result = (int)dialog.Show(hInstance, registerHomeApp);
            registerHomeApp = dialog.LauncherRegistrationPending();
        } while (result == IDRETRY);

        return result;
    }
}
