#include "Dialog.hpp"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/Window.hpp"

namespace FluentDesign
{
    void Dialog::CenterDialog(HWND hwnd)
    {
        int screenWidth = GetSystemMetrics(SM_CXSCREEN);
        int screenHeight = GetSystemMetrics(SM_CYSCREEN);

        SIZE sz = GetDialogDesignSize();
        sz.cx = m_theme.DpiScale(sz.cx);
        sz.cy = m_theme.DpiScale(sz.cy);

        // Calculate center position
        int x = (screenWidth - sz.cx) / 2;
        int y = (screenHeight - sz.cy) / 2;

        // Move dialog to center
        SetWindowPos(hwnd, NULL, x, y, sz.cx, sz.cy, SWP_NOZORDER);
    }

    BOOL Dialog::OnInitDialog(HWND hwnd)
    {
        m_theme.AttachDlg(hwnd);
        CenterDialog(hwnd);
        Create();

        m_theme.DpiUnscaleChilds(hwnd, m_designedPositions);
        return FALSE;
    }

    BOOL Dialog::OnDpiChanged(HWND hwnd)
    {
        m_theme.DpiScaleChilds(hwnd, m_designedPositions);
        RedrawWindow(m_hDialog, NULL, NULL, RDW_ALLCHILDREN | RDW_INVALIDATE);
        return FALSE;
    }

    BOOL Dialog::OnPaint(HWND hwnd)
    {
        DoubleBuferedPaint paint(hwnd);
        DrawDialog(paint.MemDC(), paint.ClientRect());
        return TRUE;
    }

    void Dialog::DrawDialog(HDC hdc, RECT clientRect)
    {
        Gdiplus::Graphics graphics(hdc);
        Gdiplus::RectF rect = Gdiplus::ToRectF(clientRect);
        rect.Inflate(1, 1);

        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        Gdiplus::RectF panelRect = rect;
        panelRect.Height = rect.Height - m_theme.DpiScaleF(GetFooterDesignHeight()) + 1;

        Gdiplus::SolidBrush panelBrush(m_theme.GetColor(GetDialogColor()));
        graphics.FillRectangle(&panelBrush, panelRect);

        Gdiplus::RectF footerRect = rect;
        footerRect.Y = panelRect.GetBottom() - 1;
        footerRect.Height = m_theme.DpiScaleF(GetFooterDesignHeight());

        Gdiplus::SolidBrush footerBrush(m_theme.GetColor(GetFooterColor()));
        graphics.FillRectangle(&footerBrush, footerRect);

        for (auto &a : m_designedPositions)
        {
            if (IsWindowVisible(a.first))
            {
                m_theme.DrawChildFocus(hdc, m_hDialog, a.first);
            }
        }
    }

    BOOL Dialog::OnErase(HDC hdc, HWND child)
    {
        RECT dialogRect;
        GetClientRect(m_hDialog, &dialogRect);

        if(child)
        {
            RECT clientRect;
            GetClientRect(child, &clientRect);

            RECT childRect = clientRect;
            Window::GetChildRect(child, &childRect);

            float panelHeight = dialogRect.bottom - m_theme.DpiScaleF(GetFooterDesignHeight());

            HBRUSH hBrush = CreateSolidBrush(m_theme.GetColorRef(
                childRect.top >= panelHeight ? GetFooterColor() : GetDialogColor()
            ));

            FillRect(hdc, &clientRect, hBrush);
            DeleteObject(hBrush);

            if ( child == GetFocus())
            {
                m_theme.DrawChildFocus(hdc, child, child);
            }
        }
        SetWindowLong(m_hDialog, DWLP_MSGRESULT, 1);
        return TRUE;
    }

    BOOL Dialog::OnNcCalcSize(HWND hwnd, NCCALCSIZE_PARAMS *params)
    {
        InflateRect(&params->rgrc[0], -1, -1);
        SetWindowLong(hwnd, DWLP_MSGRESULT, 0);
        return TRUE;
    }

    INT_PTR Dialog::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_INITDIALOG:
            return OnInitDialog(hwnd);

        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
            case IDCANCEL:
                OnCancel();
                return TRUE;
            }
            break;
        case WM_NCCALCSIZE:
            return OnNcCalcSize(hwnd, (NCCALCSIZE_PARAMS*) lParam);
        case WM_DPICHANGED:
            return OnDpiChanged(hwnd);
        case WM_PAINT:
            return OnPaint(hwnd);
        case WM_ERASEBKGND:
            return OnErase((HDC)wParam, (HWND)lParam);
        case WM_NCHITTEST:
            SetWindowLong(hwnd, DWLP_MSGRESULT, HTCAPTION);
            return TRUE;
        }
        return FALSE;
    }

    INT_PTR Dialog::DialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        Dialog *This = nullptr;

        if (msg == WM_INITDIALOG)
        {
            // Store 'this' pointer in window user data
            This = (Dialog *)lParam;
            SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)This);
            This->m_hDialog = hwnd;
        }
        else
        {
            // Get 'this' pointer from window user data
            This = (Dialog *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
        }

        if (This)
        {
            return This->InstanceDialogProc(hwnd, msg, wParam, lParam);
        }

        return FALSE;
    }

    INT_PTR Dialog::Show(HWND hParent, DWORD style, DWORD extendedStyle)
    {
        struct alignas(DWORD)
        {
            DLGTEMPLATE dialog;
            WORD menu, windowClass, title;
        } layout{};
        layout.dialog.style = DS_MODALFRAME | WS_POPUP | WS_CLIPCHILDREN | WS_CAPTION | style;
        layout.dialog.dwExtendedStyle = WS_EX_WINDOWEDGE | extendedStyle;
        return DialogBoxIndirectParam(GetModuleHandle(nullptr), &layout.dialog, hParent, DialogProc, (LPARAM)this);
    }

    void Dialog::OnCancel()
    {
        EndDialog(m_hDialog, IDCANCEL);
    }

    void Dialog::OnOK()
    {
        EndDialog(m_hDialog, IDOK);
    }
}
