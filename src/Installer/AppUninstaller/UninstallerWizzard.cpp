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

#include <windows.h>
#include <filesystem>
#include <iterator>
#include <vector>
#include "UninstallerWizzard.hpp"
#include "Installer/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Process.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Localization.hpp"

namespace AnyFSE::Wizzard
{
    namespace fs = std::filesystem;

    namespace
    {
        Logger log = LogManager::GetLogger("Uninstaller");
        constexpr UINT StartUninstallMessage = WM_APP + 1;
    }

    HRESULT UninstallerWizzard::Show(WizzardId id, WizzardOption option)
    {
        m_startImmediately = id == WizzardId::UninstallProgress;
        m_onlyAll = m_startImmediately || option == WizzardOption::OnlyAll;

        const INT_PTR result = ShowModal(GetModuleHandle(nullptr));
        if (result == -1)
            log.Error(log.APIError(), "Cannot create uninstaller dialog");
        return result == -1 ? E_FAIL : m_result;
    }

    INT_PTR UninstallerWizzard::InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (msg != StartUninstallMessage)
            return WizzardDialog::InstanceDialogProc(hwnd, msg, wParam, lParam);

        if (m_startImmediately)
        {
            m_startImmediately = false;
            // The posted message can arrive before the modal loop shows the dialog.
            Process::BringWindowToForeground(hwnd, SW_SHOWNORMAL);
            RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            OnUninstall();
        }
        return TRUE;
    }

    void UninstallerWizzard::Create()
    {
        CreatePage();
        UpdateDialogTitle();

        if (m_startImmediately)
        {
            ShowProgressPage();
            PostMessage(m_hDialog, StartUninstallMessage, 0, 0);
        }
        else
            ShowWelcomePage();
    }

    void UninstallerWizzard::OnCancel()
    {
        if (!m_busy && !m_startImmediately)
            Dialog::OnCancel();
    }

    void UninstallerWizzard::UpdateDialogTitle()
    {
        SetWindowText(m_hDialog, Translate(L"uninstallerWindowTitle").c_str());
    }

    std::list<HWND> UninstallerWizzard::CreatePage()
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

        const int radioHeight = m_theme.DpiScale(Layout_ButtonHeight);
        const int textTop = rc.top + m_theme.DpiScale(Layout_CaptionHeight);
        const int radioTop = textTop + m_theme.DpiScale(34);
        const int radioIndent = m_theme.DpiScale(8);

        const auto selectRadio = [](CheckBox& radio, CheckBox& other)
        {
            // BM_SETCHECK clears WS_TABSTOP on the unchecked radio, but keyboard navigation needs both.
            other.SetCheck(false).SetTabStop(true);
            radio.SetCheck(true).SetTabStop(true);
        };
        const auto createRadio = [&](CheckBox& radio, CheckBox& other, int top)
        {
            HWND hwnd = radio.Create(m_hDialog, rc.left + radioIndent, top, width - radioIndent, radioHeight).GetHwnd();
            SendMessage(hwnd, BM_SETSTYLE, BS_RADIOBUTTON, FALSE);
            radio.OnButtonDown = [selectRadio, &radio, &other]() { selectRadio(radio, other); };
            page.push_back(hwnd);
        };
        createRadio(m_currentUserRadio, m_allUsersRadio, radioTop);
        createRadio(m_allUsersRadio, m_currentUserRadio, radioTop + radioHeight);
        const bool canRemoveCurrentUser = !m_onlyAll;
        m_currentUserRadio.Enable(canRemoveCurrentUser);
        if (canRemoveCurrentUser)
            selectRadio(m_currentUserRadio, m_allUsersRadio);
        else
            selectRadio(m_allUsersRadio, m_currentUserRadio);

        // Keep the description behind the radio buttons in the gap between paragraphs.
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
        m_captionStatic.SetColor(Theme::Colors::TextAccented);

        return page;
    }

    void UninstallerWizzard::ShowPage(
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
        m_imageStatic.LoadIcon(icon.empty() ? Paths::ExeFileName().native() : icon, 128);

        m_captionStatic.SetText(caption);
        m_textStatic.SetText(text);
        m_rightButton.SetText(buttonRight);
        m_rightButton.OnChanged = callbackRight;
        m_rightButton.Show(!buttonRight.empty());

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

    void UninstallerWizzard::ShowWelcomeControls(bool show)
    {
        m_languageButton.Show(show);
        m_currentUserRadio.Show(show);
        m_allUsersRadio.Show(show);
    }

    void UninstallerWizzard::ShowWelcomePage()
    {
        m_currentUserRadio.SetText(Translate(L"uninstallCurrentUser"));
        m_allUsersRadio.SetText(Translate(L"uninstallAllUsers"));
        ShowWelcomeControls(true);
        ShowPage(Icon_Delete,
            Translate(L"uninstallerWelcomeCaption"),
            Translate(L"uninstallerWelcomeDescription"),
            Translate(L"cancelBtn"), delegate(OnCancel),
            Translate(L"uninstallBtn"), delegate(OnConfirmUninstall)
        );
    }

    void UninstallerWizzard::ShowPermissionError()
    {
        ShowErrorPage(Translate(L"insufficientPermissionsCaption") + L"\n\n" + Translate(L"uninstallPermissionsDescription"));
        Process::BringWindowToForeground(m_hDialog, SW_RESTORE);
        SendMessage(m_hDialog, WM_NEXTDLGCTL, (WPARAM)m_rightButton.GetHwnd(), TRUE);
    }

    void UninstallerWizzard::ShowProgressPage()
    {
        ShowWelcomeControls(false);
        ShowPage(Icon_Progress,
            Translate(L"uninstallerProgressCaption"),
            Translate(L"progressPreparation"),
            L"", delegate(OnCancel));
    }

    void UninstallerWizzard::OnConfirmUninstall()
    {
        m_stage = !m_onlyAll && m_currentUserRadio.GetCheck() ? WizzardStage::UninstallUser : WizzardStage::UninstallAll;
        ShowProgressPage();
        OnUninstall();
    }

    void UninstallerWizzard::OnUninstall()
    {
        m_busy = true;
        m_result = m_action(m_stage, [this](bool success, const std::wstring& key)
        {
            m_progress.SetStatus(success, key);
            m_textStatic.SetText(m_progress.GetProgressText());
            RedrawWindow(m_hDialog, nullptr, nullptr, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_UPDATENOW);
        });
        m_busy = false;
        if (m_result == S_OK)
            ShowCompletePage();
        else if (m_result == S_FALSE)
            OnCancel();
        else if (m_result == E_ACCESSDENIED)
            ShowPermissionError();
        else
        {
            m_progress.SetStatus(false, L"");
            ShowErrorPage(m_progress.GetProgressText(4));
        }
    }

    void UninstallerWizzard::ShowCompletePage()
    {
        ShowWelcomeControls(false);
        ShowPage(Icon_Done,
            Translate(L"doneBtn"),
            Translate(m_stage == WizzardStage::UninstallUser ? L"uninstallerCurrentUserDoneDescription" : L"uninstallerDoneDescription"),
            Translate(L"doneBtn"), delegate(OnOK)
        );
    }

    void UninstallerWizzard::ShowErrorPage(const std::wstring &text)
    {
        ShowWelcomeControls(false);
        ShowPage(Icon_Error,
                 Translate(L"uninstallationErrorCaption"),
                 text,
                 Translate(L"closeBtn"), delegate(OnCancel));
        std::error_code error;
        m_logButton.SetText(Translate(L"showLogBtn"));
        m_logButton.Show(fs::is_regular_file(Paths::UserTempPath() / Installer::Constants::InstallerLogFile, error));
    }

    void UninstallerWizzard::PopulateLanguageMenu()
    {
        std::vector<Popup::PopupItem> items;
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

    void UninstallerWizzard::OnSelectLanguage(const std::wstring &localeCode)
    {
        Tools::Localization::InitializeWizzard(localeCode);

        PopulateLanguageMenu();
        UpdateDialogTitle();
        ShowWelcomePage();
    }

}
