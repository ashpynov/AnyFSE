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
#include "AppUninstaller.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Process.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Localization.hpp"

namespace AnyFSE::Installer
{
    namespace fs = std::filesystem;

    std::list<HWND> AppUninstaller::CreatePage()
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
        const bool canRemoveCurrentUser = m_initialPage == Welcome && m_mode == UninstallMode::Full && CanRemoveCurrentUser();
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
        m_logButton.OnChanged = []() { Process::ShowInFolder(LogManager::Path()); };
        m_logButton.Show(false);

        PopulateLanguageMenu();
        m_languageButton.Show(false);

        m_captionStatic.SetLarge(true);
        m_captionStatic.SetColor(Theme::Colors::TextAccented);

        return page;
    }

    void AppUninstaller::ShowPage(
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

    void AppUninstaller::ShowWelcomeControls(bool show)
    {
        m_languageButton.Show(show);
        m_currentUserRadio.Show(show);
        m_allUsersRadio.Show(show);
    }

    void AppUninstaller::ShowWelcomePage()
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

    void AppUninstaller::ShowPermissionError()
    {
        ShowErrorPage(Translate(L"insufficientPermissionsCaption") + L"\n\n" + Translate(L"uninstallPermissionsDescription"));
        Process::BringWindowToForeground(m_hDialog, SW_RESTORE);
        SendMessage(m_hDialog, WM_NEXTDLGCTL, (WPARAM)m_rightButton.GetHwnd(), TRUE);
    }

    void AppUninstaller::ShowProgressPage()
    {
        ShowWelcomeControls(false);
        ShowPage(Icon_Progress,
            Translate(L"uninstallerProgressCaption"),
            Translate(L"progressPreparation"),
            L"", delegate(OnCancel));
    }

    std::wstring AppUninstaller::GetProgressText(int lines) const
    {
        std::wstring text;
        std::list<std::wstring>::const_iterator first = m_progressStatus.begin();
        if (m_progressStatus.size() > (size_t)lines)
            std::advance(first, m_progressStatus.size() - lines);
        for (; first != m_progressStatus.end(); ++first)
        {
            if (!first->empty() && first->front() != L'\x2713' && first->front() != L'\x2715')
                text += L" \x2012  ";
            text += *first + L"\n";
        }
        return text;
    }

    void AppUninstaller::SetCurrentProgress(const std::wstring &status)
    {
        m_progressStatus.push_back(status);
        LogManager::GetLogger("Uninstaller").Info("Starting step: %ls", status.c_str());
        RefreshProgress();
    }

    void AppUninstaller::RefreshProgress()
    {
        if (m_hDialog)
        {
            m_textStatic.SetText(GetProgressText());
            RedrawWindow(m_hDialog, nullptr, nullptr, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_UPDATENOW);
        }
    }

    void AppUninstaller::CheckSuccess(bool success)
    {
        const DWORD error = success ? ERROR_SUCCESS : GetLastError();
        std::wstring &step = m_progressStatus.back();
        LogManager::GetLogger("Uninstaller").Info("%ls - %s", step.c_str(), success ? "OK" : "FAIL");
        step.insert(0, success ? L"\x2713 " : L"\x2715 ");
        RefreshProgress();
        if (!success)
            throw Logger::APIError(error ? error : ERROR_INSTALL_FAILURE);
    }

    void AppUninstaller::ShowCompletePage()
    {
        ShowWelcomeControls(false);
        ShowPage(Icon_Done,
            Translate(L"doneBtn"),
            Translate(m_mode == UninstallMode::CurrentUser ? L"uninstallerCurrentUserDoneDescription" : L"uninstallerDoneDescription"),
            Translate(L"doneBtn"), delegate(OnDone)
        );
    }

    void AppUninstaller::ShowErrorPage(const std::wstring &text)
    {
        ShowWelcomeControls(false);
        ShowPage(Icon_Error,
                 Translate(L"uninstallationErrorCaption"),
                 text,
                 Translate(L"closeBtn"), delegate(OnCancel));
        std::error_code error;
        m_logButton.SetText(Translate(L"showLogBtn"));
        m_logButton.Show(!LogManager::Path().empty() && fs::is_regular_file(LogManager::Path(), error));
    }

    void AppUninstaller::PopulateLanguageMenu()
    {
        std::vector<Popup::PopupItem> items;
        for (const auto &locale : Tools::Localization::EnumerateResourceLocales())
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

    void AppUninstaller::OnSelectLanguage(const std::wstring &localeCode)
    {
        Tools::Localization::InitializeFromLocales(localeCode);

        PopulateLanguageMenu();
        UpdateDialogTitle();
        ShowWelcomePage();
    }

}
