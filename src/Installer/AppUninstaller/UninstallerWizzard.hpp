#pragma once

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

#include "Installer/Wizzard.hpp"
#include <list>
#include <map>
#include "Tools/Localization.hpp"
#include "Installer/Wizzard.Dialog.hpp"
#include "FluentDesign/Button.hpp"
#include "FluentDesign/CheckBox.hpp"
#include "FluentDesign/TextBox.hpp"
#include "FluentDesign/Static.hpp"


namespace AnyFSE::Wizzard
{
    using namespace FluentDesign;

    class UninstallerWizzard : private WizzardDialog
    {
        public:
            HRESULT Show(WizzardId id, WizzardOption option);

            explicit UninstallerWizzard(const ActionCallback& action)
                : m_action(action)
                , m_captionStatic(m_theme)
                , m_textStatic(m_theme)
                , m_imageStatic(m_theme)
                , m_currentUserRadio(m_theme)
                , m_allUsersRadio(m_theme)
                , m_leftButton(m_theme)
                , m_rightButton(m_theme)
                , m_languageButton(m_theme)
                , m_logButton(m_theme)
            {}

        private:
            const ActionCallback& m_action;
            bool m_startImmediately = false;
            bool m_onlyAll = false;
            bool m_busy = false;
            WizzardStage m_stage = WizzardStage::UninstallAll;
            HRESULT m_result = S_FALSE;
            WizzardProgress m_progress;

            const wchar_t * Icon_Delete = L"C:\\Windows\\system32\\imageres.dll,-55";
            const wchar_t * Icon_Progress = L"C:\\Windows\\system32\\imageres.dll,-5357";
            const wchar_t * Icon_Error = L"C:\\Windows\\system32\\imageres.dll,-98";
            const wchar_t * Icon_Done = L"C:\\Windows\\system32\\imageres.dll,-1400";

            Static m_imageStatic;
            Static m_captionStatic;
            Static m_textStatic;
            CheckBox m_currentUserRadio;
            CheckBox m_allUsersRadio;
            Button m_leftButton;
            Button m_rightButton;
            Button m_languageButton;
            Button m_logButton;

        private:
            void Create() override;
            SIZE GetDialogDesignSize() override { return {Layout_DialogWidth, 344}; }
            INT_PTR InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;

            std::list<HWND> CreatePage();
            void ShowPage(
                const std::wstring &icon,
                const std::wstring &caption,
                const std::wstring &text,
                const std::wstring &buttonRight,
                const std::function<void()> &callbackRight,
                const std::wstring &buttonLeft=L"",
                const std::function<void()> &callbackLeft=[](){}
            );
            void ShowWelcomeControls(bool show);
            void ShowWelcomePage();
            void ShowProgressPage();
            void ShowPermissionError();
            void ShowCompletePage();
            void ShowErrorPage(const std::wstring& text);
            void PopulateLanguageMenu();
            void OnSelectLanguage(const std::wstring &localeCode);
            void UpdateDialogTitle();

            void OnCancel() override;
            void OnConfirmUninstall();
            void OnUninstall();
    };
}
