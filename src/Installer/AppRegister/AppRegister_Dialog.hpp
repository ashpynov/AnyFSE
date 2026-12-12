#pragma once

#include <thread>
#include "FluentDesign/Dialog.hpp"
#include "FluentDesign/Static.hpp"
#include "FluentDesign/Button.hpp"

namespace AnyFSE::Installer
{
    class RegisterDialog : private FluentDesign::Dialog
    {
    public:
        RegisterDialog();
        ~RegisterDialog();
        INT_PTR Show(HWND parent);

    private:
        static constexpr int Layout_DialogWidth = 540;
        static constexpr int Layout_DialogHeight = 280;
        static constexpr int Layout_Margins = 16;
        static constexpr int Layout_ImageWidth = 48;
        static constexpr int Layout_ImageTop = 6;
        static constexpr int Layout_IconSize = 128;
        static constexpr int Layout_CaptionHeight = 48;
        static constexpr int Layout_ButtonWidth = 100;
        static constexpr int Layout_ButtonHeight = 32;
        static constexpr int Layout_ButtonPadding = 16;
        static constexpr int Layout_LanguageMenuWidth = 170;

        enum class Page { Welcome, License, Progress, Done, Error };
        Page m_page = Page::Welcome;
        FluentDesign::Static m_image;
        FluentDesign::Static m_caption;
        FluentDesign::Static m_text;
        FluentDesign::Button m_next;
        FluentDesign::Button m_cancel;
        FluentDesign::Button m_language;
        std::thread m_worker;
        std::wstring m_error;
        std::wstring m_progressText;
        bool m_success = false;
        DWORD m_errorCode = ERROR_SUCCESS;

        void Create() override;
        SIZE GetDialogDesignSize() override { return {Layout_DialogWidth, Layout_DialogHeight}; }
        float GetFooterDesignHeight() const override { return Layout_ButtonHeight + Layout_Margins * 2; }
        void OnCancel() override;
        void OnOK() override;
        INT_PTR InstanceDialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) override;
        void ShowPage(Page page);
        void PopulateLanguageMenu();
        void OnSelectLanguage(const std::wstring &localeCode);
        void StartRegistration();
        void SetCurrentProgress(const std::wstring &status);
        void CheckSuccess(bool success);
    };

}
