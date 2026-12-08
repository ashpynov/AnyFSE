// MIT License
//
// Copyright (c) 2025 Artem Shpynov
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "InstallerWizzard.hpp"
#include "App/Constants.hpp"
#include "App/GamingExperience.hpp"
#include "Installer/Constants.hpp"
#include "Tools/Localization.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Process.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Registry.hpp"
#include "Installer/Admin.hpp"

namespace AnyFSE::Wizzard
{
    namespace
    {
        constexpr wchar_t Icon_EULA[] = L"C:\\Windows\\system32\\imageres.dll,-81";
        constexpr wchar_t Icon_Error[] = L"C:\\Windows\\system32\\imageres.dll,-98";
        constexpr wchar_t Icon_Permission[] = L"C:\\Windows\\system32\\imageres.dll,-105";
        constexpr wchar_t Icon_Done[] = L"C:\\Windows\\system32\\imageres.dll,-1400";
        constexpr wchar_t Icon_Progress[] = L"C:\\Windows\\system32\\imageres.dll,-5357";
        constexpr wchar_t Icon_Users[] = L"C:\\Windows\\system32\\imageres.dll,-88";
    }

    HRESULT InstallerWizzard::Show(WizzardId id, WizzardOption option)
    {
        m_isUpdate = id == WizzardId::Update;
        m_canInstallForAllUsers = Installer::Admin::IsRunningAsAdministrator() != FALSE;
        m_allUsersRadio.SetCheck(m_canInstallForAllUsers && option == WizzardOption::InstallForAllUsers);
        const INT_PTR result = ShowModal(GetModuleHandle(nullptr));
        return result == -1 ? E_FAIL : m_result;
    }

    void InstallerWizzard::OnCancel()
    {
        if (!m_busy)
            Dialog::OnCancel();
    }

    void InstallerWizzard::Create()
    {
        UpdateDialogTitle();

        CreatePage();

        if (!App::GamingExperience::ApiIsAvailable)
        {
            m_result = E_INSTALATION_ERROR;
            ShowErrorPage(
                Translate(L"notSupportedCaption"),
                Translate(L"notSupportedDescription"),
                Icon_Error
            );
        }
        else
        {
            ShowWelcomePage();
        }
    }

    void InstallerWizzard::UpdateDialogTitle()
    {
        std::wstring title = TranslateF(
            m_isUpdate ? L"updaterWindowTitle" : L"installerWindowTitle",
            Unicode::to_wstring(VER_VERSION_STR).c_str());
        SetWindowText(m_hDialog, title.c_str());
    }

    std::list<HWND> InstallerWizzard::CreatePage()
    {
        RECT rc;
        GetClientRect(m_hDialog, &rc);

        rc.left += m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2);
        InflateRect(&rc, -m_theme.DpiScale(Layout_Margins), -m_theme.DpiScale(Layout_Margins));
        int width = rc.right - rc.left;

        std::list<HWND> page;

        page.push_back(m_imageStatic.Create(m_hDialog,
            rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins),
            rc.top + m_theme.DpiScale(Layout_ImageTop),
            m_theme.DpiScale(Layout_ImageWidth),
            m_theme.DpiScale(Layout_ImageWidth)
        ));

        page.push_back( m_captionStatic.Create(m_hDialog,
            rc.left,
            rc.top,
            width,
            m_theme.DpiScale(Layout_CaptionHeight)
        ));

        const int textTop = rc.top + m_theme.DpiScale(Layout_CaptionHeight);
        page.splice(page.end(), CreateScopeRadios(m_currentUserRadio, m_allUsersRadio, rc,
            textTop + m_theme.DpiScale(8)));
        m_allUsersRadio.Enable(m_canInstallForAllUsers);
        m_currentUserRadio.Show(false);
        m_allUsersRadio.Show(false);

        // Create the description behind the radio buttons, as in the uninstaller.
        HWND description = m_textStatic.Create(m_hDialog, rc.left, textTop, width,
            rc.bottom - textTop - m_theme.DpiScale(Layout_ButtonHeight + Layout_ButtonPadding));
        SetWindowLongPtr(description, GWL_STYLE, GetWindowLongPtr(description, GWL_STYLE) | WS_CLIPSIBLINGS);
        page.push_back(description);

        page.push_back( m_leftButton.Create(m_hDialog,
            rc.right - m_theme.DpiScale(Layout_ButtonWidth * 2 + Layout_ButtonPadding),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth),
            m_theme.DpiScale(Layout_ButtonHeight)
        ).GetHwnd());

        page.push_back( m_rightButton.Create(m_hDialog,
            rc.right - m_theme.DpiScale(Layout_ButtonWidth),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth),
            m_theme.DpiScale(Layout_ButtonHeight)
        ).GetHwnd());

        page.push_back(m_languageButton
            .Create(m_hDialog,
                rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2),
                rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
                m_theme.DpiScale(Layout_ButtonHeight * 2),
                m_theme.DpiScale(Layout_ButtonHeight))
            .SetIcon(L"\xE164")
            .SetFlat(true)
            .GetHwnd()
        );

        page.push_back(m_logButton.Create(m_hDialog,
            rc.left - m_theme.DpiScale(Layout_ImageWidth + Layout_Margins * 2),
            rc.bottom - m_theme.DpiScale(Layout_ButtonHeight),
            m_theme.DpiScale(Layout_ButtonWidth * 2), m_theme.DpiScale(Layout_ButtonHeight))
            .SetText(Translate(L"showLogBtn"))
            .SetLinkStyle()
            .GetHwnd());
        m_logButton.SetSize(m_theme.DpiScale(Layout_ButtonWidth * 2), m_theme.DpiScale(Layout_ButtonHeight));
        m_logButton.OnChanged = []() { Process::ShowInFolder((Paths::UserTempPath() / Installer::Constants::InstallerLogFile).native()); };
        m_logButton.Show(false);

        PopulateLanguageMenu();
        m_languageButton.Show(false);

        m_captionStatic.SetLarge(true);
        m_captionStatic.SetColor(FluentDesign::Theme::Colors::TextAccented);

        return page;
    }

    void InstallerWizzard::ShowPage(
        const std::wstring &icon,
        const std::wstring &caption,
        const std::wstring &text,
        const std::wstring &buttonRight,
        const std::function<void()> &callbackRight,
        const std::wstring &buttonLeft,
        const std::function<void()> &callbackLeft)
    {
        const bool suspendRedraw = (GetWindowLongPtr(m_hDialog, GWL_STYLE) & WS_VISIBLE) != 0;
        if (suspendRedraw)
            SendMessage(m_hDialog, WM_SETREDRAW, FALSE, 0);
        m_logButton.Show(false);
        m_currentUserRadio.Show(false);
        m_allUsersRadio.Show(false);
        m_imageStatic.LoadIcon(icon.empty() ? Paths::ExeFileName().native() : icon, 128);

        m_captionStatic.SetText(caption);
        m_textStatic.SetText(text);
        ShowWindow(m_textStatic.GetHwnd(), text.empty() ? SW_HIDE : SW_SHOWNOACTIVATE);

        if( !buttonRight.empty())
        {
            m_rightButton.SetText(buttonRight);
            m_rightButton.OnChanged = callbackRight;
            m_rightButton.Show(true);
        }
        else
        {
            m_rightButton.Show(false);
        }


        if( !buttonLeft.empty())
        {
            m_leftButton.SetText(buttonLeft);
            m_leftButton.OnChanged = callbackLeft;
            m_leftButton.Show(true);
        }
        else
        {
            m_leftButton.Show(false);
        }

        if (suspendRedraw)
            SendMessage(m_hDialog, WM_SETREDRAW, TRUE, 0);
        RedrawWindow(m_hDialog, NULL, NULL, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_UPDATENOW);
    }

    void InstallerWizzard::ShowWelcomePage()
    {
        m_languageButton.Show(true);
        if (m_isUpdate)
        {
            ShowPage(L"",
                Translate(L"updaterWelcomeCaption"),
                TranslateF(L"updaterWelcomeDescription", Unicode::to_wstring(VER_VERSION_STR).c_str()),
                Translate(L"cancelBtn"), delegate(OnCancel),
                Translate(L"updateBtn"), delegate(ShowInstallScopePage)
            );
        }
        else
        {
            ShowPage(L"",
                Translate(L"installerWelcomeCaption"),
                TranslateF(L"installerWelcomeDescription", Unicode::to_wstring(VER_VERSION_STR).c_str()),
                Translate(L"cancelBtn"), delegate(OnCancel),
                Translate(L"nextBtn"), delegate(ShowLicensePage)
            );
        }
    }

    void InstallerWizzard::ShowLicensePage()
    {
        m_languageButton.Show(false);
        ShowPage(Icon_EULA,
            Translate(L"licenseCaption"),

            Translate(L"licenseDescription"),

            Translate(L"cancelBtn"), delegate(OnCancel),
            Translate(L"acceptBtn"), delegate(ShowInstallScopePage)
        );
    }

    void InstallerWizzard::ShowInstallScopePage()
    {
        const bool installedForAllUsers = Registry::KeyExists(App::Constants::UninstallAnyFseRegKey);
        if (installedForAllUsers || Registry::KeyExists(App::Constants::AnyFseUsersRegKey))
        {
            m_allUsersRadio.SetCheck(installedForAllUsers);
            ShowXboxModeCheckPage();
            return;
        }
        m_languageButton.Show(false);
        ShowPage(Icon_Users, Translate(L"installerScopeCaption"), L"",
            Translate(L"cancelBtn"), delegate(OnCancel), Translate(L"installBtn"), delegate(ShowXboxModeCheckPage));
        m_currentUserRadio.SetText(Translate(L"scopeCurrentUser")).Show(true);
        m_allUsersRadio.SetText(Translate(L"scopeAllUsers")).Show(true);
    }

    void InstallerWizzard::ShowXboxModeCheckPage()
    {
        if (App::GamingExperience::IsGamingHandheld())
        {
            OnInstall();
            return;
        }

        ShowPage(
            Icon_Permission,
            Translate(L"settingsChooseHomeApp"),
            Translate(L"xboxModeCheckDescription"),
            Translate(L"cancelBtn"), delegate(OnCancel),
            Translate(L"enableBtn"), delegate(OnInstall));
    }

    void InstallerWizzard::ShowProgressPage()
    {
        m_languageButton.Show(false);
        ShowPage(Icon_Progress,
            m_isUpdate ? Translate(L"updaterProgressCaption") : Translate(L"installerProgressCaption"),
            Translate(L"progressPreparation"),
            L"", delegate(OnCancel));
    }

    void InstallerWizzard::ShowCompletePage()
    {
        m_languageButton.Show(false);
        if (m_isUpdate)
        {
            ShowPage(Icon_Done,
                Translate(L"doneBtn"),
                Translate(L"updaterDoneDescription"),
                Translate(L"doneBtn"), delegate(OnOK)
            );
        }
        else
        {
            ShowPage(Icon_Done,
                Translate(L"doneBtn"),
                Translate(L"installerDoneDescription"),
                Translate(L"configureBtn"), delegate(OnSettings),
                Translate(L"doneBtn"), delegate(OnOK)
            );
        }
    }

    void InstallerWizzard::ShowErrorPage(const std::wstring &caption, const std::wstring &text, const std::wstring &icon)
    {
        m_languageButton.Show(false);
        ShowPage(icon.empty() ? Icon_Error : icon,
                 caption,
                 text,
                 Translate(L"closeBtn"), delegate(OnCancel));

        m_logButton.SetText(Translate(L"showLogBtn"));
        std::error_code error;
        m_logButton.Show(std::filesystem::is_regular_file(Paths::UserTempPath() / Installer::Constants::InstallerLogFile, error));
    }

    void InstallerWizzard::PopulateLanguageMenu()
    {
        std::vector<FluentDesign::Popup::PopupItem> items;
        for (const auto &locale : Tools::Localization::EnumerateWizzardLocales())
        {
            items.emplace_back(
                Unicode::to_upper(locale.code) == Unicode::to_upper(Tools::Localization::GetCurrentLocale())
                    ? L"\xE1D2"
                    : L"\xEA3F",
                 locale.language,
                 [this, code = locale.code]() { OnSelectLanguage(code); }
            );
        }

        if (!items.empty())
        {
            m_languageButton.SetMenu(items, m_theme.DpiScale(170), TPM_LEFTALIGN);
            m_languageButton.OnChanged = [this]() { m_languageButton.ShowMenu(); };
        }
        m_languageButton.SetText(Unicode::to_upper(Tools::Localization::GetCurrentLocale()).substr(0, 2));
    }

    void InstallerWizzard::OnSelectLanguage(const std::wstring &localeCode)
    {
        Tools::Localization::InitializeWizzard(localeCode);

        PopulateLanguageMenu();
        UpdateDialogTitle();
        ShowWelcomePage();
    }


    void InstallerWizzard::WaitForThread(std::thread &worker)
    {
        const HANDLE workerHandle = worker.native_handle();
        MSG message = {};
        bool quit = false;
        int quitCode = 0;
        while (MsgWaitForMultipleObjectsEx(1, &workerHandle, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) != WAIT_OBJECT_0)
        {
            while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
            {
                if (message.message == WM_QUIT)
                {
                    quit = true;
                    quitCode = (int)message.wParam;
                }
                else if (!IsDialogMessage(m_hDialog, &message))
                {
                    TranslateMessage(&message);
                    DispatchMessage(&message);
                }
            }
        }
        worker.join();
        if (quit)
            PostQuitMessage(quitCode);
    }

    void InstallerWizzard::OnInstall()
    {
        m_busy = true;
        ShowProgressPage();
        HRESULT result = E_INSTALATION_ERROR;
        const bool installForAllUsers = m_canInstallForAllUsers && m_allUsersRadio.GetCheck();

        std::thread worker([this, &result, installForAllUsers]()
        {
            result = m_action(installForAllUsers ? WizzardStage::InstallAll : WizzardStage::InstallUser,
                [window = m_hDialog](bool success, const std::wstring& key)
            {
                SendMessage(window, ProgressMessage, (WPARAM)success, (LPARAM)key.c_str());
            });
        });
        WaitForThread(worker);

        m_result = result;
        m_busy = false;
        if (m_result == S_OK)
            ShowCompletePage();
        else if (m_result == S_FALSE)
            OnCancel();
        else
        {
            m_progress.SetStatus(false, L"");
            ShowErrorPage(Translate(L"installationErrorCaption"), m_progress.GetProgressText(4));
        }
    }

    void InstallerWizzard::OnSettings()
    {
        Process::StartProtocol(App::Constants::AnyFseProtocolSettings);
        EndDialog(m_hDialog, IDOK);
    }
}
