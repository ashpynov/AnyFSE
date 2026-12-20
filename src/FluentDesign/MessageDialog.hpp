#pragma once

#include "Dialog.hpp"
#include "Button.hpp"
#include "Static.hpp"

namespace FluentDesign
{
    class MessageDialog : public Dialog
    {
    public:
        INT_PTR Show(HWND owner, const std::wstring &icon, const std::wstring &title, const std::wstring &text,
            const std::wstring &confirm, const std::wstring &cancel = L"");

    private:
        std::wstring m_iconPath;
        std::wstring m_title;
        std::wstring m_text;
        std::wstring m_confirmText;
        std::wstring m_cancelText;
        Static m_image{m_theme};
        Static m_caption{m_theme};
        Static m_description{m_theme};
        Button m_confirm{m_theme};
        Button m_cancel{m_theme};

        void Create() override;
        SIZE GetDialogDesignSize() override;
        float GetFooterDesignHeight() const override;
        BOOL OnInitDialog(HWND hwnd) override;
        BOOL OnErase(HDC hdc, HWND child) override;
        INT_PTR InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;
    };
}
