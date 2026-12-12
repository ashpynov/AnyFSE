#include "AppRegister_Dialog.hpp"
#include "AppRegister.hpp"

#include <stdexcept>
#include <winrt/base.h>
#include "App/GamingExperience.hpp"
#include "Logging/Logger.hpp"
#include "Tools/Localization.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Unicode.hpp"

namespace AnyFSE::Installer
{
    static constexpr UINT CompleteMessage = WM_APP + 72;
    static constexpr wchar_t Icon_EULA[] = L"C:\\Windows\\system32\\imageres.dll,-81";
    static constexpr wchar_t Icon_Progress[] = L"C:\\Windows\\system32\\imageres.dll,-5357";
    static constexpr wchar_t Icon_Done[] = L"C:\\Windows\\system32\\imageres.dll,-1400";
    static constexpr wchar_t Icon_Error[] = L"C:\\Windows\\system32\\imageres.dll,-98";

    RegisterDialog::RegisterDialog()
        : m_image(m_theme), m_caption(m_theme), m_text(m_theme), m_next(m_theme), m_cancel(m_theme), m_language(m_theme)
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

    INT_PTR ShowRegisterDialog(HWND parent)
    {
        return RegisterDialog().Show(parent);
    }

    void RegisterDialog::Create()
    {
        SetWindowText(m_hDialog, TranslateF(L"installerWindowTitle", Unicode::to_wstring(VER_VERSION_STR).c_str()).c_str());
        RECT rc;
        GetClientRect(m_hDialog, &rc);

        rc.left += m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2);
        InflateRect(&rc, -m_theme.DpiScale(Layout_Margins), -m_theme.DpiScale(Layout_Margins));
        int width = rc.right - rc.left;

        m_image.Create(m_hDialog,
            rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins),
            rc.top + m_theme.DpiScale(Layout_ImageTop),
            m_theme.DpiScale(Layout_ImageWidth),
            m_theme.DpiScale(Layout_ImageWidth)
        );

        m_caption.Create(m_hDialog,
            rc.left,
            rc.top,
            width,
            m_theme.DpiScale(Layout_CaptionHeight)
        );

        m_text.Create(m_hDialog,
            rc.left,
            rc.top + m_theme.DpiScale(Layout_CaptionHeight),
            width,
            rc.bottom - rc.top - m_theme.DpiScale(Layout_CaptionHeight + Layout_ButtonHeight + Layout_ButtonPadding)
        );

        m_next.Create(m_hDialog,
            rc.right - m_theme.DpiScale(Layout_ButtonWidth * 2 + Layout_ButtonPadding),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth),
            m_theme.DpiScale(Layout_ButtonHeight)
        );

        m_cancel.Create(m_hDialog,
            rc.right - m_theme.DpiScale(Layout_ButtonWidth),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth),
            m_theme.DpiScale(Layout_ButtonHeight)
        );

        m_language.Create(m_hDialog,
            rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonHeight * 2),
            m_theme.DpiScale(Layout_ButtonHeight)
        ).SetIcon(L"\xE164").SetFlat(true);
        PopulateLanguageMenu();

        m_caption.SetLarge(true);
        m_caption.SetColor(FluentDesign::Theme::Colors::TextAccented);

        m_next.OnChanged = [this]() { OnOK(); };
        m_cancel.OnChanged = [this]() { if (m_page == Page::Done) OnOK(); else OnCancel(); };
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
        m_language.Show(page == Page::Welcome || page == Page::License);
        m_next.Show(page != Page::Error && page != Page::Done);
        if (page != Page::Progress)
            m_next.ClearProgress();
        m_next.Enable(page != Page::Progress);
        m_cancel.Show(page != Page::Progress);
        m_cancel.SetText(Translate(page == Page::Done ? L"doneBtn" : page == Page::Error ? L"closeBtn" : L"cancelBtn"));
        switch (page)
        {
        case Page::Welcome:
            m_image.LoadIcon(Paths::ExeFileName().native(), Layout_IconSize);
            m_caption.SetText(Translate(L"installerWelcomeCaption"));
            m_text.SetText(TranslateF(L"registerWelcomeDescription", Unicode::to_wstring(VER_VERSION_STR).c_str()));
            m_next.SetText(Translate(L"nextBtn"));
            break;
        case Page::License:
            m_image.LoadIcon(Icon_EULA, Layout_IconSize);
            m_caption.SetText(Translate(L"licenseCaption"));
            m_text.SetText(Translate(L"licenseDescription"));
            m_next.SetText(Translate(L"acceptBtn"));
            break;
        case Page::Progress:
            m_image.LoadIcon(Icon_Progress, Layout_IconSize);
            m_caption.SetText(Translate(L"installerProgressCaption"));
            m_text.SetText(Translate(L"progressPreparation"));
            m_next.SetText(L"");
            m_next.SetIndeterminateProgress();
            break;
        case Page::Done:
            m_image.LoadIcon(Icon_Done, Layout_IconSize);
            m_caption.SetText(Translate(L"doneBtn"));
            m_text.SetText(Translate(L"registerDoneDescription"));
            break;
        case Page::Error:
            m_image.LoadIcon(Icon_Error, Layout_IconSize);
            m_caption.SetText(Translate(L"installationErrorCaption"));
            m_text.SetText(m_progressText.empty() ? m_error : m_progressText + L"\n\n" + m_error);
            break;
        }
        RedrawWindow(m_hDialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }

    void RegisterDialog::PopulateLanguageMenu()
    {
        std::vector<FluentDesign::Popup::PopupItem> items;
        for (const Localization::LocaleInfo &locale : Localization::EnumerateResourceLocales())
        {
            items.emplace_back(
                Unicode::to_upper(locale.code) == Unicode::to_upper(Localization::GetCurrentLocale()) ? L"\xE1D2" : L"\xEA3F",
                locale.language,
                [this, code = locale.code]() { OnSelectLanguage(code); }
            );
        }

        if (!items.empty())
        {
            m_language.SetMenu(items, m_theme.DpiScale(Layout_LanguageMenuWidth), TPM_LEFTALIGN);
            m_language.OnChanged = [this]() { m_language.ShowMenu(); };
        }
        m_language.SetText(Unicode::to_upper(Localization::GetCurrentLocale()).substr(0, 2));
    }

    void RegisterDialog::OnSelectLanguage(const std::wstring &localeCode)
    {
        Localization::InitializeFromLocales(localeCode);
        PopulateLanguageMenu();
        SetWindowText(m_hDialog, TranslateF(L"installerWindowTitle", Unicode::to_wstring(VER_VERSION_STR).c_str()).c_str());
        ShowPage(m_page);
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
                    m_error = Translate(L"installationErrorCaption");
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
        // Keep the same system frame and client area as the installer.
        if (message == WM_NCCALCSIZE || message == WM_NCHITTEST)
            return FALSE;
        if (message == WM_INITDIALOG)
        {
            SetWindowLongPtr(hwnd, GWL_STYLE, GetWindowLongPtr(hwnd, GWL_STYLE) | WS_MINIMIZEBOX);
            SetWindowLongPtr(hwnd, GWL_EXSTYLE, GetWindowLongPtr(hwnd, GWL_EXSTYLE) | WS_EX_APPWINDOW | WS_EX_COMPOSITED);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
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
