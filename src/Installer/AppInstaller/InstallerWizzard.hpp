#pragma once

#include <list>
#include "Installer/Wizzard.hpp"
#include "Installer/Wizzard.Dialog.hpp"
#include "FluentDesign/Button.hpp"
#include "FluentDesign/Static.hpp"

namespace AnyFSE::Wizzard
{
    class InstallerWizzard : private WizzardDialog
    {
    public:
        explicit InstallerWizzard(const ActionCallback& action) : m_action(action) {}
        HRESULT Show(WizzardId id);

    private:
        const ActionCallback& m_action;
        bool m_isUpdate = false;
        bool m_busy = false;
        HRESULT m_result = S_FALSE;
        WizzardProgress m_progress;

        FluentDesign::Static m_imageStatic{m_theme};
        FluentDesign::Static m_captionStatic{m_theme};
        FluentDesign::Static m_textStatic{m_theme};
        FluentDesign::Button m_leftButton{m_theme};
        FluentDesign::Button m_rightButton{m_theme};
        FluentDesign::Button m_languageButton{m_theme};
        FluentDesign::Button m_logButton{m_theme};

        void Create() override;
        void OnCancel() override;
        void OnInstall();
        void OnSettings();
        std::list<HWND> CreatePage();
        void ShowPage(
            const std::wstring &icon,
            const std::wstring &caption,
            const std::wstring &text,
            const std::wstring &buttonRight,
            const std::function<void()> &callbackRight,
            const std::wstring &buttonLeft=L"",
            const std::function<void()> &callbackLeft={}
        );
        void ShowWelcomePage();
        void ShowLicensePage();
        void ShowXboxModeCheckPage();
        void ShowProgressPage();
        void ShowCompletePage();
        void PopulateLanguageMenu();
        void OnSelectLanguage(const std::wstring &localeCode);
        void UpdateDialogTitle();

        void ShowErrorPage(const std::wstring &caption, const std::wstring &text, const std::wstring &icon = L"");
    };
}
