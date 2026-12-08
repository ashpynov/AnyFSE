#include <thread>
#include "FluentDesign/Dialog.hpp"
#include "FluentDesign/Static.hpp"
#include "FluentDesign/Button.hpp"
#include "AppRegister.hpp"

#include <stdexcept>
#include <winrt/base.h>
#include "App/GamingExperience.hpp"
#include "Logging/Logger.hpp"
#include "Tools/Localization.hpp"
#include "Tools/Unicode.hpp"

namespace AnyFSE::App
{
    class RegisterDialog : private FluentDesign::Dialog
    {
    public:
        RegisterDialog();
        ~RegisterDialog();
        INT_PTR Show(HWND parent);

    private:
        enum class Page { Welcome, License, Progress, Done, Error };
        Page m_page = Page::Welcome;
        FluentDesign::Static m_caption;
        FluentDesign::Static m_text;
        FluentDesign::Button m_next;
        FluentDesign::Button m_cancel;
        std::thread m_worker;
        std::wstring m_error;
        std::wstring m_progressText;
        bool m_success = false;
        DWORD m_errorCode = ERROR_SUCCESS;

        void Create() override;
        SIZE GetDialogDesignSize() override { return {540, 300}; }
        float GetFooterDesignHeight() const override { return 64.f; }
        void OnCancel() override;
        void OnOK() override;
        INT_PTR InstanceDialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) override;
        void ShowPage(Page page);
        void StartRegistration();
        void SetCurrentProgress(const std::wstring &status);
        void CheckSuccess(bool success);
    };

    static constexpr UINT CompleteMessage = WM_APP + 72;

    RegisterDialog::RegisterDialog()
        : m_caption(m_theme), m_text(m_theme), m_next(m_theme), m_cancel(m_theme)
    {
    }

    RegisterDialog::~RegisterDialog()
    {
        if (m_worker.joinable())
            m_worker.join();
    }

    INT_PTR RegisterDialog::Show(HWND parent)
    {
        return Dialog::Show(parent);
    }

    INT_PTR Show(HWND parent)
    {
        return RegisterDialog().Show(parent);
    }

    void RegisterDialog::Create()
    {
        SetWindowText(m_hDialog, Translate(L"registerWindowTitle").c_str());
        m_caption.Create(m_hDialog, m_theme.DpiScale(24), m_theme.DpiScale(16), m_theme.DpiScale(492), m_theme.DpiScale(48));
        m_caption.SetLarge(true);
        m_caption.SetColor(FluentDesign::Theme::Colors::TextAccented);
        m_text.Create(m_hDialog, m_theme.DpiScale(24), m_theme.DpiScale(68), m_theme.DpiScale(492), m_theme.DpiScale(144));
        m_next.Create(m_hDialog, m_theme.DpiScale(292), m_theme.DpiScale(244), m_theme.DpiScale(104), m_theme.DpiScale(32));
        m_cancel.Create(m_hDialog, m_theme.DpiScale(412), m_theme.DpiScale(244), m_theme.DpiScale(104), m_theme.DpiScale(32));
        m_next.OnChanged = [this]() { OnOK(); };
        m_cancel.OnChanged = [this]() { OnCancel(); };
        if (App::GamingExperience::ApiIsAvailable)
            ShowPage(Page::Welcome);
        else
        {
            m_error = Translate(L"notSupportedDescription");
            ShowPage(Page::Error);
        }
    }

    void RegisterDialog::ShowPage(Page page)
    {
        m_page = page;
        m_next.Show(page != Page::Error);
        if (page != Page::Progress)
            m_next.ClearProgress();
        m_next.Enable(page != Page::Progress);
        m_cancel.Show(page != Page::Progress && page != Page::Done);
        m_cancel.SetText(Translate(page == Page::Error ? L"closeBtn" : L"cancelBtn"));
        switch (page)
        {
        case Page::Welcome:
            m_caption.SetText(Translate(L"registerWelcomeCaption"));
            m_text.SetText(Translate(L"registerWelcomeDescription"));
            m_next.SetText(Translate(L"nextBtn"));
            break;
        case Page::License:
            m_caption.SetText(Translate(L"licenseCaption"));
            m_text.SetText(Translate(L"licenseDescription"));
            m_next.SetText(Translate(L"acceptBtn"));
            break;
        case Page::Progress:
            m_caption.SetText(Translate(L"registerProgressCaption"));
            m_text.SetText(Translate(L"progressPreparation"));
            m_next.SetText(L"");
            m_next.SetIndeterminateProgress();
            break;
        case Page::Done:
            m_caption.SetText(Translate(L"doneBtn"));
            m_text.SetText(Translate(L"registerDoneDescription"));
            m_next.SetText(Translate(L"doneBtn"));
            break;
        case Page::Error:
            m_caption.SetText(Translate(L"registerErrorCaption"));
            m_text.SetText(m_error);
            break;
        }
        RedrawWindow(m_hDialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }

    void RegisterDialog::OnCancel()
    {
        if (m_page != Page::Progress)
            Dialog::OnCancel();
    }

    void RegisterDialog::OnOK()
    {
        switch (m_page)
        {
        case Page::Welcome: ShowPage(Page::License); break;
        case Page::License: StartRegistration(); break;
        case Page::Done: Dialog::OnOK(); break;
        default: break;
        }
    }

    void RegisterDialog::StartRegistration()
    {
        ShowPage(Page::Progress);
        SetCurrentProgress(Translate(L"progressRegisterPackage"));
        try
        {
            m_worker = std::thread([this]()
            {
                try
                {
                    m_success = Register();
                    m_errorCode = m_success ? ERROR_SUCCESS : GetLastError();
                }
                catch (const winrt::hresult_error &error)
                {
                    m_error = error.message().c_str();
                }
                catch (const std::exception &error)
                {
                    m_error = Unicode::to_wstring(error.what());
                }
                catch (...)
                {
                    m_error = Translate(L"registerErrorCaption");
                }
                PostMessage(m_hDialog, CompleteMessage, 0, 0);
            });
        }
        catch (const std::exception &error)
        {
            m_error = Unicode::to_wstring(error.what());
            ShowPage(Page::Error);
        }
    }

    void RegisterDialog::SetCurrentProgress(const std::wstring &status)
    {
        m_progressText = status;
        m_text.SetText(status);
    }

    void RegisterDialog::CheckSuccess(bool success)
    {
        SetCurrentProgress((success ? L"\x2713 " : L"\x2715 ") + m_progressText);
        if (!success)
        {
            if (!m_error.empty())
                throw std::runtime_error(Unicode::to_string(m_error));
            throw Logging::Logger::APIError(m_errorCode);
        }
    }

    INT_PTR RegisterDialog::InstanceDialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == CompleteMessage)
        {
            m_worker.join();
            try
            {
                CheckSuccess(m_success);
                ShowPage(Page::Done);
            }
            catch (const std::exception &error)
            {
                m_error = Unicode::to_wstring(error.what());
                ShowPage(Page::Error);
            }
            return TRUE;
        }
        if (message == WM_CLOSE)
        {
            OnCancel();
            return TRUE;
        }
        return Dialog::InstanceDialogProc(hwnd, message, wParam, lParam);
    }
}
