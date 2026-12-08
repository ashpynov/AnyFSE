#include "Wizzard.Dialog.hpp"
#include "Installer/Resource.h"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/Localization.hpp"

namespace AnyFSE::Wizzard
{
    std::list<HWND> WizzardDialog::CreateScopeRadios(FluentDesign::CheckBox& currentUser, FluentDesign::CheckBox& allUsers,
        const RECT& area, int top, bool allUsersFirst)
    {
        const bool selectAll = allUsers.GetCheck();
        const int height = m_theme.DpiScale(Layout_ButtonHeight);
        const int indent = m_theme.DpiScale(8);
        std::list<HWND> controls;
        const auto selectRadio = [](FluentDesign::CheckBox& radio, FluentDesign::CheckBox& other)
        {
            // BM_SETCHECK clears WS_TABSTOP on the unchecked radio, but keyboard navigation needs both.
            other.SetCheck(false).SetTabStop(true);
            radio.SetCheck(true).SetTabStop(true);
        };
        const auto createRadio = [&](FluentDesign::CheckBox& radio, FluentDesign::CheckBox& other, int y)
        {
            HWND hwnd = radio.Create(m_hDialog, area.left + indent, y, area.right - area.left - indent, height).GetHwnd();
            SendMessage(hwnd, BM_SETSTYLE, BS_RADIOBUTTON, FALSE);
            radio.OnButtonDown = [selectRadio, &radio, &other]() { selectRadio(radio, other); };
            controls.push_back(hwnd);
        };
        if (allUsersFirst)
        {
            createRadio(allUsers, currentUser, top);
            createRadio(currentUser, allUsers, top + height);
        }
        else
        {
            createRadio(currentUser, allUsers, top);
            createRadio(allUsers, currentUser, top + height);
        }
        if (selectAll) selectRadio(allUsers, currentUser);
        else selectRadio(currentUser, allUsers);
        return controls;
    }

    void WizzardProgress::SetStatus(bool success, const std::wstring& key)
    {
        if (!key.empty())
            m_progressStatus.push_back(Translate(key));
        if ((key.empty() || !success) && !m_progressStatus.empty() && m_progressStatus.back().find_first_of(L"\x2713\x2715") != 0)
            m_progressStatus.back().insert(0, success ? L"\x2713 " : L"\x2715 ");
    }

    std::wstring WizzardProgress::GetProgressText(size_t lines) const
    {
        std::wstring text;
        auto first = m_progressStatus.begin();
        if (m_progressStatus.size() > lines)
            std::advance(first, m_progressStatus.size() - lines);
        for (; first != m_progressStatus.end(); ++first)
        {
            if (!first->empty() && first->front() != L'\x2713' && first->front() != L'\x2715')
                text += L" \x2012  ";
            text += *first + L"\n";
        }
        return text;
    }

    INT_PTR WizzardDialog::ShowModal(HINSTANCE iconModule)
    {
        m_iconModule = iconModule;
        return Dialog::Show(nullptr, WS_MINIMIZEBOX, WS_EX_APPWINDOW | WS_EX_COMPOSITED);
    }

    BOOL WizzardDialog::OnInitDialog(HWND hwnd)
    {
        if (m_iconModule)
        {
            SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)LoadIcon(m_iconModule, MAKEINTRESOURCE(IDI_INSTALLER_ICON)));
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)LoadImage(m_iconModule, MAKEINTRESOURCE(IDI_INSTALLER_ICON), IMAGE_ICON,
                GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
        }
        Dialog::OnInitDialog(hwnd);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        return TRUE;
    }

    BOOL WizzardDialog::OnDpiChanged(HWND hwnd)
    {
        const bool visible = (GetWindowLongPtr(hwnd, GWL_STYLE) & WS_VISIBLE) != 0;
        if (visible)
            SendMessage(hwnd, WM_SETREDRAW, FALSE, 0);
        Dialog::OnDpiChanged(hwnd);
        if (visible)
            SendMessage(hwnd, WM_SETREDRAW, TRUE, 0);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        return TRUE;
    }

    BOOL WizzardDialog::OnErase(HDC hdc, HWND child)
    {
        if (!child)
        {
            RECT rect;
            GetClientRect(m_hDialog, &rect);
            DrawDialog(hdc, rect);
            SetWindowLongPtr(m_hDialog, DWLP_MSGRESULT, 1);
            return TRUE;
        }

        Dialog::OnErase(hdc, child);
        // A radio button's focus frame can overlap the adjacent description.
        HWND focused = GetFocus();
        if (focused && focused != child && GetParent(focused) == m_hDialog)
            m_theme.DrawChildFocus(hdc, child, focused);
        return TRUE;
    }

    INT_PTR WizzardDialog::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case ProgressMessage:
            // SendMessage keeps the worker's string alive until this handler returns.
            m_progress.SetStatus(wParam != FALSE, (const wchar_t*)lParam);
            m_textStatic.SetText(m_progress.GetProgressText());
            RedrawWindow(hwnd, nullptr, nullptr, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_UPDATENOW);
            return TRUE;
        case WM_NCCALCSIZE:
        case WM_NCHITTEST:
            // Use the system caption and client area instead of the frameless dialog.
            return FALSE;
        case WM_CLOSE:
            OnCancel();
            return TRUE;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED && !m_designedPositions.empty())
                RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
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
        case WM_PRINTCLIENT:
            {
                FluentDesign::DoubleBuferedPaint paint(hwnd, (HDC)wParam);
                DrawDialog(paint.MemDC(), paint.ClientRect());
                return TRUE;
            }
        case WM_PRINT:
            SetWindowLongPtr(hwnd, DWLP_MSGRESULT, DefWindowProc(hwnd, msg, wParam, lParam));
            return TRUE;
        }
        return Dialog::InstanceDialogProc(hwnd, msg, wParam, lParam);
    }
}
