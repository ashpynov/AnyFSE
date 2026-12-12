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
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <string>
#include <filesystem>

#include <filesystem>
#include <ShlObj.h>

#include "Tools/Process.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Localization.hpp"
#include "App/Constants.hpp"
#include "App/GamingExperience.hpp"
#include "AppTask/AppTask.hpp"
#include "AppInstaller.hpp"
#include "AppInstaller/Zip.hpp"
#include "Logging/LogManager.hpp"

#pragma comment(lib, "urlmon.lib")

namespace AnyFSE
{
    namespace fs = std::filesystem;
    static Logger log = LogManager::GetLogger("Installer");

    std::list<HWND> AppInstaller::CreatePage()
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

        page.push_back( m_textStatic.Create(m_hDialog,
            rc.left,
            rc.top + m_theme.DpiScale(Layout_CaptionHeight),
            width,
            rc.bottom - rc.top - m_theme.DpiScale(Layout_CaptionHeight + Layout_ButtonHeight + Layout_ButtonPadding)
        ));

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
            //.SetText(Translate(L"language"))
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

    void AppInstaller::ShowPage(
        const std::wstring &icon,
        const std::wstring &caption,
        const std::wstring &text,
        const std::wstring &buttonRight,
        const std::function<void()> &callbackRight,
        const std::wstring &buttonLeft,
        const std::function<void()> &callbackLeft,
        bool showBrowse)
    {
        const bool suspendRedraw = (GetWindowLongPtr(m_hDialog, GWL_STYLE) & WS_VISIBLE) != 0;
        if (suspendRedraw)
            SendMessage(m_hDialog, WM_SETREDRAW, FALSE, 0);
        m_logButton.Show(false);
        m_imageStatic.LoadIcon(icon.empty() ? Paths::ExeFileName().native() : icon, 128);

        m_captionStatic.SetText(caption);
        m_textStatic.SetText(text);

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

    void AppInstaller::ShowWelcomePage()
    {
        m_languageButton.Show(true);
        if (m_isUpdate)
        {
            ShowPage(L"",
                Translate(L"updaterWelcomeCaption"),
                TranslateF(L"updaterWelcomeDescription", Unicode::to_wstring(APP_VERSION).c_str()),
                Translate(L"cancelBtn"), delegate(OnCancel),
                Translate(L"updateBtn"), delegate(ShowXboxModeCheckPage)
            );
        }
        else
        {
            ShowPage(L"",
                Translate(L"installerWelcomeCaption"),
                TranslateF(L"installerWelcomeDescription", Unicode::to_wstring(APP_VERSION).c_str()),
                Translate(L"cancelBtn"), delegate(OnCancel),
                Translate(L"nextBtn"), delegate(ShowLicensePage)
            );
        }
    }

    void AppInstaller::ShowLicensePage()
    {
        m_languageButton.Show(false);
        ShowPage(Icon_EULA,
            Translate(L"licenseCaption"),

            Translate(L"licenseDescription"),

            Translate(L"cancelBtn"), delegate(OnCancel),
            Translate(L"acceptBtn"), delegate(ShowXboxModeCheckPage)
        );
    }

    void AppInstaller::ShowXboxModeCheckPage()
    {
        if (GamingExperience::IsGamingHandheld())
        {
            OnInstall();
            return;
        }

        ShowPage(
            Icon_Permission,
            Translate(L"settingsChooseHomeApp"),
            Translate(L"xboxModeCheckDescription"),
            Translate(L"cancelBtn"), delegate(OnCancel),
            Translate(L"enableBtn"), delegate(OnEnableHomeAppSelection));
    }

    void AppInstaller::OnEnableHomeAppSelection()
    {
        if (SUCCEEDED(AppTask::EnableGamingHandheld()))
        {
            OnInstall();
        }
    }

    void AppInstaller::ShowProgressPage()
    {
        m_languageButton.Show(false);
        ShowPage(Icon_Progress,
            m_isUpdate ? Translate(L"updaterProgressCaption") : Translate(L"installerProgressCaption"),
            Translate(L"progressPreparation"),
            L"", delegate(OnCancel));
    }

    void AppInstaller::ShowCompletePage()
    {
        m_languageButton.Show(false);
        if (m_isUpdate)
        {
            ShowPage(Icon_Done,
                Translate(L"doneBtn"),
                Translate(L"updaterDoneDescription"),
                Translate(L"doneBtn"), delegate(OnDone)
            );
        }
        else
        {
            ShowPage(Icon_Done,
                Translate(L"doneBtn"),
                Translate(L"installerDoneDescription"),
                Translate(L"configureBtn"), delegate(OnSettings),
                IsConfigured() ? Translate(L"doneBtn") : L"", delegate(OnDone)
            );
        }
    }

    bool AppInstaller::IsConfigured()
    {
        return fs::exists(Paths::ConfigPath() / App::Constants::AnyFseConfigFile);
    }

    void AppInstaller::ShowErrorPage(const std::wstring &caption, const std::wstring &text, const std::wstring &icon)
    {
        m_languageButton.Show(false);
        ShowPage(icon.empty() ? Icon_Error : icon,
                 caption,
                 text,
                 Translate(L"closeBtn"), delegate(OnCancel));

        m_logButton.SetText(Translate(L"showLogBtn"));
        m_logButton.Show(!LogManager::Path().empty());
    }

    void AppInstaller::PopulateLanguageMenu()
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

    void AppInstaller::OnSelectLanguage(const std::wstring &localeCode)
    {
        Tools::Localization::InitializeFromLocales(localeCode);

        PopulateLanguageMenu();
        UpdateDialogTitle();
        ShowWelcomePage();
    }


    #define TRY(hr) if (FAILED((hr))) break;
    #define FREE(f) if (f) f->Release();

    std::wstring AppInstaller::GetProgressText(int lines)
    {
        std::wstring progress;

        auto it = m_progressStatus.begin();
        if (m_progressStatus.size() > lines)
        {
            std::advance(it, m_progressStatus.size() - lines);
        }
        for (; it != m_progressStatus.end(); ++it)
        {
            std::wstring prefix = (*it)[0] < L'\x2000' ? L" \x2012  " : L"";
            progress += prefix + *it + L"\n";
        }
        return progress;
    }
    void AppInstaller::SetCurrentProgress(const std::wstring& status)
    {
        m_progressStatus.push_back(status);
        if (m_hDialog)
        {
            m_textStatic.SetText(GetProgressText(5));
            RedrawWindow(m_hDialog, NULL, NULL, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_UPDATENOW);
        }
    }

    void AppInstaller::CheckSuccess(bool bSuccess)
    {
        const DWORD error = bSuccess ? ERROR_SUCCESS : GetLastError();
        log.Info("%s - %s", Unicode::to_string(m_progressStatus.back()).c_str(), bSuccess ? "OK" : "FAIL");

        std::wstring step = (bSuccess ? L"\x2713 ": L"\x2715 ") + m_progressStatus.back();
        m_progressStatus.pop_back();
        SetCurrentProgress(step);
        if (!bSuccess)
        {
            throw Logging::Logger::APIError(error);
        }
    }

    bool AppInstaller::DeleteOldVersion()
    {
        const std::wstring uninstaller = Registry::ReadString(registryPath, L"UninstallString");
        std::error_code error;
        if (uninstaller.empty() || !fs::exists(uninstaller, error))
        {
            return true;
        }
        // Execute uninstaller
        SHELLEXECUTEINFO sei = { sizeof(sei) };
        sei.lpFile = uninstaller.c_str();
        sei.lpParameters = App::Constants::UninstallerUpdateArguments;
        sei.nShow = SW_HIDE;
        sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;

        if (ShellExecuteEx(&sei) && sei.hProcess)
        {
            WaitForSingleObject(sei.hProcess, INFINITE);
            CloseHandle(sei.hProcess);
        }
        return true;
    }

#ifdef OFFLINE_INSTALLER
    bool AppInstaller::ExtractEmbeddedZip(const std::wstring &path)
    {
        try {
            std::filesystem::create_directories(path);
        } catch (const std::filesystem::filesystem_error&) {
            throw std::exception("Cannot create binary folder");
        }

        HINSTANCE hInstance = GetModuleHandle(NULL);

        // Find the embedded ZIP archive (RCDATA is a numeric resource type).
        HRSRC hResource = FindResource(hInstance, MAKEINTRESOURCE(IDR_EMBEDDED_ZIP), RT_RCDATA);
        if (!hResource)
        {
            throw std::exception("Instalation file is corrupted. No packed files resource.");
        }

        // Load the resource
        HGLOBAL hGlobal = LoadResource(hInstance, hResource);
        if (!hGlobal)
        {
            throw std::exception("Instalation file is corrupted. Cannot load packed files.");
        }

        // Get resource data
        LPVOID zipData = LockResource(hGlobal);
        DWORD zipSize = SizeofResource(hInstance, hResource);

        if (!zipData || zipSize == 0)
        {
            throw std::exception("Instalation file is corrupted. No ZIP data.");
        }

        bool success = ToolsEx::Zip::Extract(zipData, zipSize, path);
        if (!success)
        {
            throw std::exception("Instalation file is corrupted. Failed unpacking.");
        }

        return success;
    }
#else
    bool AppInstaller::DownloadFiles(const std::wstring &path)
    {
        try {
            std::filesystem::create_directories(path);
        } catch (const std::filesystem::filesystem_error&) {
            throw std::exception("Cannot create binary folder");
        }
        const std::wstring rootPath = std::wstring(App::Constants::GitHubReleaseRoot) + Unicode::to_wstring(APP_VERSION);
        const std::wstring rootPathAlt = std::wstring(App::Constants::CodebergReleaseRoot) + Unicode::to_wstring(APP_VERSION);
        const std::wstring zipName = std::wstring(App::Constants::ReleaseZipPrefix) + Unicode::to_wstring(APP_VERSION) + App::Constants::ZipExtension;
        const std::wstring zipArchive = path + L"\\" + zipName;

        HRESULT hr = URLDownloadToFileW(
            NULL,
            (rootPath + L"/" + zipName).c_str(),
            zipArchive.c_str(),
            0,
            NULL);

        if (FAILED(hr))
        {
            hr = URLDownloadToFileW(
                NULL,
                (rootPathAlt + L"/" + zipName).c_str(),
                zipArchive.c_str(),
                0,
                NULL);
        }

        if (FAILED(hr))
        {
            throw std::runtime_error("Download failed");
        }

        bool success = ToolsEx::Zip::Extract(zipArchive, path);
        DeleteFile(zipArchive.c_str());
        if (!success)
        {
            throw std::runtime_error("Download failed unpacking");
        }

        return true;
    }
#endif

    void AppInstaller::OnSettings()
    {
        Process::StartProtocol(App::Constants::AnyFseProtocolSettings);
        EndDialog(m_hDialog, IDOK);
    }

    void AppInstaller::OnDone()
    {
        EndDialog(m_hDialog, IDOK);
    }

}
