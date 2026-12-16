#pragma once

#include <thread>
#include <mutex>
#include "Installer/Wizzard.hpp"
#include "Installer/Wizzard.Dialog.hpp"
#include "FluentDesign/Static.hpp"
#include "FluentDesign/Button.hpp"

namespace AnyFSE::Wizzard
{
    class RegisterWizzard : private WizzardDialog
    {
    public:
        explicit RegisterWizzard(const ActionCallback& action);
        ~RegisterWizzard();
        HRESULT Show();

    private:
        static constexpr int Layout_IconSize = 128;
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
        const ActionCallback& m_action;
        HRESULT m_result = S_FALSE;
        std::mutex m_lock;
        std::wstring m_status;

        void Create() override;
        void OnCancel() override;
        void OnOK() override;
        INT_PTR InstanceDialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) override;
        void ShowPage(Page page);
        void PopulateLanguageMenu();
        void OnSelectLanguage(const std::wstring &localeCode);
        void StartRegistration();
        void SetCurrentProgress(const std::wstring &status);
        void OnRegister(bool success, const std::wstring& key);
    };

}
