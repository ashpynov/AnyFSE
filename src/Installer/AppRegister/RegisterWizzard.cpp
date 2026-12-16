#include "RegisterWizzard.hpp"

#include <exception>
#include "App/GamingExperience.hpp"
#include "Tools/Localization.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Unicode.hpp"

namespace AnyFSE::Wizzard
{
    static constexpr UINT StatusMessage = WM_APP + 71;
    static constexpr UINT CompleteMessage = WM_APP + 72;
    static constexpr wchar_t Icon_EULA[] = L"C:\\Windows\\system32\\imageres.dll,-81";
    static constexpr wchar_t Icon_Progress[] = L"C:\\Windows\\system32\\imageres.dll,-5357";
    static constexpr wchar_t Icon_Done[] = L"C:\\Windows\\system32\\imageres.dll,-1400";
    static constexpr wchar_t Icon_Error[] = L"C:\\Windows\\system32\\imageres.dll,-98";

    RegisterWizzard::RegisterWizzard(const ActionCallback& action)
        : m_image(m_theme), m_caption(m_theme), m_text(m_theme), m_next(m_theme), m_cancel(m_theme), m_language(m_theme), m_action(action)
    {
    }

    RegisterWizzard::~RegisterWizzard()
    {
        if (m_worker.joinable())
            m_worker.join();
    }

    HRESULT RegisterWizzard::Show()
    {
        const INT_PTR result = ShowModal();
        return result == -1 ? E_FAIL : result == IDOK ? S_OK : FAILED(m_result) ? m_result : S_FALSE;
    }

    void RegisterWizzard::Create()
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
            m_result = E_INSTALATION_ERROR;
            m_error = Translate(L"notSupportedDescription");
            ShowPage(Page::Error);
        }
    }

    void RegisterWizzard::ShowPage(Page page)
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

    void RegisterWizzard::PopulateLanguageMenu()
    {
        std::vector<FluentDesign::Popup::PopupItem> items;
        for (const Localization::LocaleInfo &locale : Localization::EnumerateWizzardLocales())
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

    void RegisterWizzard::OnSelectLanguage(const std::wstring &localeCode)
    {
        Localization::InitializeWizzard(localeCode);
        PopulateLanguageMenu();
        SetWindowText(m_hDialog, TranslateF(L"installerWindowTitle", Unicode::to_wstring(VER_VERSION_STR).c_str()).c_str());
        ShowPage(m_page);
    }

    void RegisterWizzard::OnCancel()
    {
        if (m_page != Page::Progress)
            Dialog::OnCancel();
    }

    void RegisterWizzard::OnOK()
    {
        switch (m_page)
        {
        case Page::Welcome: ShowPage(Page::License); break;
        case Page::License: StartRegistration(); break;
        case Page::Done: Dialog::OnOK(); break;
        default: break;
        }
    }

    void RegisterWizzard::StartRegistration()
    {
        ShowPage(Page::Progress);
        try
        {
            m_worker = std::thread([this]()
            {
                const HRESULT result = m_action(WizzardStage::RegisterUser, [this](bool success, const std::wstring& key)
                {
                    OnRegister(success, key);
                });
                PostMessage(m_hDialog, CompleteMessage, (WPARAM)result, 0);
            });
        }
        catch (const std::exception &error)
        {
            m_result = E_INSTALATION_ERROR;
            m_error = Unicode::to_wstring(error.what());
            ShowPage(Page::Error);
        }
    }

    void RegisterWizzard::SetCurrentProgress(const std::wstring &status)
    {
        m_progressText = status;
        m_text.SetText(status);
    }

    void RegisterWizzard::OnRegister(bool success, const std::wstring& key)
    {
        std::lock_guard<std::mutex> guard(m_lock);
        if (!key.empty())
            m_status = Translate(key);
        if (key.empty() || !success)
            m_status.insert(0, success ? L"\x2713 " : L"\x2715 ");
        PostMessage(m_hDialog, StatusMessage, 0, 0);
    }

    INT_PTR RegisterWizzard::InstanceDialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == StatusMessage)
        {
            std::lock_guard<std::mutex> guard(m_lock);
            SetCurrentProgress(m_status);
            return TRUE;
        }
        if (message == CompleteMessage)
        {
            m_worker.join();
            m_result = (HRESULT)wParam;
            if (m_result == S_OK)
                ShowPage(Page::Done);
            else if (m_result == S_FALSE)
                Dialog::OnCancel();
            else
            {
                m_error = Translate(L"installationErrorCaption");
                ShowPage(Page::Error);
            }
            return TRUE;
        }
        return WizzardDialog::InstanceDialogProc(hwnd, message, wParam, lParam);
    }
}
