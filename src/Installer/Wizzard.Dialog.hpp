#pragma once

#include <list>
#include "FluentDesign/Dialog.hpp"

namespace AnyFSE::Wizzard
{
    class WizzardProgress
    {
    public:
        void SetStatus(bool success, const std::wstring& key);
        std::wstring GetProgressText(size_t lines = 5) const;

    private:
        std::list<std::wstring> m_progressStatus;
    };

    class WizzardDialog : protected FluentDesign::Dialog
    {
    protected:
        static constexpr int Layout_DialogWidth = 540;
        static constexpr int Layout_DialogHeight = 280;
        static constexpr int Layout_Margins = 16;
        static constexpr int Layout_ImageWidth = 48;
        static constexpr int Layout_ImageTop = 6;
        static constexpr int Layout_CaptionHeight = 48;
        static constexpr int Layout_ButtonWidth = 100;
        static constexpr int Layout_ButtonHeight = 32;
        static constexpr int Layout_ButtonPadding = 16;

        INT_PTR ShowModal(HINSTANCE iconModule = nullptr);
        INT_PTR InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;
        SIZE GetDialogDesignSize() override { return {Layout_DialogWidth, Layout_DialogHeight}; }
        float GetFooterDesignHeight() const override { return Layout_ButtonHeight + Layout_Margins + Layout_ButtonPadding; }

    private:
        HINSTANCE m_iconModule = nullptr;
        BOOL OnInitDialog(HWND hwnd) override;
        BOOL OnDpiChanged(HWND hwnd) override;
        BOOL OnErase(HDC hdc, HWND child) override;
    };
}
