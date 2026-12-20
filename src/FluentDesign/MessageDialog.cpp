#include "MessageDialog.hpp"

#include <algorithm>
#include "Tools/DoubleBufferedPaint.hpp"

namespace FluentDesign
{
    namespace
    {
        constexpr int DialogWidth = 540;
        constexpr int DialogHeight = 280;
        constexpr int Margin = 16;
        constexpr int ImageSize = 48;
        constexpr int CaptionHeight = 48;
        constexpr int ButtonWidth = 120;
        constexpr int SecondaryButtonWidth = 180;
        constexpr int ButtonTextPadding = 32;
        constexpr int ButtonHeight = 32;
        constexpr int FooterHeight = ButtonHeight + Margin * 2;
    }

    INT_PTR MessageDialog::Show(HWND owner, const std::wstring &icon, const std::wstring &title, const std::wstring &text,
        const std::wstring &confirm, const std::wstring &cancel)
    {
        m_iconPath = icon;
        m_title = title;
        m_text = text;
        m_confirmText = confirm;
        m_cancelText = cancel;
        return Dialog::Show(owner, WS_SYSMENU, WS_EX_COMPOSITED);
    }

    SIZE MessageDialog::GetDialogDesignSize() { return {DialogWidth, DialogHeight}; }
    float MessageDialog::GetFooterDesignHeight() const { return (float)FooterHeight; }

    BOOL MessageDialog::OnInitDialog(HWND hwnd)
    {
        const HWND owner = GetWindow(hwnd, GW_OWNER);
        RECT parent{};
        if (owner)
        {
            GetWindowRect(owner, &parent);
            SetWindowPos(hwnd, nullptr, (parent.left + parent.right) / 2, (parent.top + parent.bottom) / 2,
                0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        Dialog::OnInitDialog(hwnd);
        if (owner)
        {
            RECT bounds;
            GetWindowRect(hwnd, &bounds);
            SetWindowPos(hwnd, nullptr, (parent.left + parent.right - bounds.right + bounds.left) / 2,
                (parent.top + parent.bottom - bounds.bottom + bounds.top) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        const HWND focused = m_confirm.GetHwnd();
        m_theme.SetKeyboardFocused(focused);
        SetFocus(focused);
        return FALSE;
    }

    void MessageDialog::Create()
    {
        SetWindowText(m_hDialog, m_title.c_str());
        RECT client;
        GetClientRect(m_hDialog, &client);
        const int margin = m_theme.DpiScale(Margin);
        const int imageSize = m_theme.DpiScale(ImageSize);
        const int textLeft = margin * 2 + imageSize;
        const int textWidth = client.right - textLeft - margin;
        const int footerTop = client.bottom - m_theme.DpiScale(FooterHeight);
        const int buttonTop = client.bottom - margin - m_theme.DpiScale(ButtonHeight);
        HDC hdc = GetDC(m_hDialog);
        HGDIOBJ previousFont = SelectObject(hdc, m_theme.GetFont_Text());
        SIZE confirmSize{};
        SIZE cancelSize{};
        GetTextExtentPoint32(hdc, m_confirmText.c_str(), (int)m_confirmText.size(), &confirmSize);
        GetTextExtentPoint32(hdc, m_cancelText.c_str(), (int)m_cancelText.size(), &cancelSize);
        SelectObject(hdc, previousFont);
        ReleaseDC(m_hDialog, hdc);
        const int buttonWidth = (std::max)(m_theme.DpiScale(ButtonWidth), (int)confirmSize.cx + m_theme.DpiScale(ButtonTextPadding));
        const int cancelWidth = (std::max)(m_theme.DpiScale(SecondaryButtonWidth), (int)cancelSize.cx + m_theme.DpiScale(ButtonTextPadding));
        const int buttonHeight = m_theme.DpiScale(ButtonHeight);
        const int confirmLeft = client.right - margin - buttonWidth
            - (m_cancelText.empty() ? 0 : cancelWidth + margin);

        m_image.Create(m_hDialog, margin, margin + m_theme.DpiScale(6), imageSize, imageSize);
        m_image.LoadIcon(m_iconPath, imageSize);
        m_caption.Create(m_hDialog, m_title, textLeft, margin, textWidth, m_theme.DpiScale(CaptionHeight));
        m_caption.SetLarge(true);
        m_caption.SetColor(Theme::Colors::TextAccented);
        m_description.Create(m_hDialog, m_text, textLeft, margin + m_theme.DpiScale(CaptionHeight),
            textWidth, footerTop - margin * 2 - m_theme.DpiScale(CaptionHeight));
        m_confirm.Create(m_hDialog, m_confirmText, [this]() { OnOK(); }, confirmLeft, buttonTop, buttonWidth, buttonHeight);
        if (!m_cancelText.empty())
            m_cancel.Create(m_hDialog, m_cancelText, [this]() { EndDialog(m_hDialog, IDNO); },
                client.right - margin - cancelWidth, buttonTop, cancelWidth, buttonHeight);
    }

    BOOL MessageDialog::OnErase(HDC hdc, HWND child)
    {
        if (child) return Dialog::OnErase(hdc, child);
        RECT client;
        GetClientRect(m_hDialog, &client);
        DrawDialog(hdc, client);
        SetWindowLongPtr(m_hDialog, DWLP_MSGRESULT, 1);
        return TRUE;
    }

    INT_PTR MessageDialog::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_NCCALCSIZE:
        case WM_NCHITTEST:
            // Keep the native caption and client area, as in the wizard dialogs.
            return FALSE;
        case WM_CLOSE:
            OnCancel();
            return TRUE;
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK)
            {
                OnOK();
                return TRUE;
            }
            break;
        case WM_PRINTCLIENT:
            {
                DoubleBuferedPaint paint(hwnd, (HDC)wParam);
                DrawDialog(paint.MemDC(), paint.ClientRect());
                return TRUE;
            }
        }
        return Dialog::InstanceDialogProc(hwnd, msg, wParam, lParam);
    }
}
