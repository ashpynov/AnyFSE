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

#include <list>
#include <map>
#include "Tools/Localization.hpp"
#include "FluentDesign/Theme.hpp"
#include "FluentDesign/Button.hpp"
#include "FluentDesign/CheckBox.hpp"
#include "FluentDesign/TextBox.hpp"
#include "FluentDesign/Static.hpp"


namespace AnyFSE::Installer
{
#ifndef VER_VERSION_STR
#define VER_VERSION_STR "1.2.3"
#endif



#ifndef APP_VERSION
#define APP_VERSION VER_VERSION_STR
#endif

    using namespace FluentDesign;

    enum class UninstallMode
    {
        Full,
        Downgrade,
        Update,
        CurrentUser
    };

    class AppUninstaller
    {
        private:

        public:
            void Uninstall(UninstallMode mode = UninstallMode::Full);

            enum Pages : int
            {
                None = -1,
                Welcome = 0,
                Progress,
                Complete,
                Error,
                Count
            };

            INT_PTR Show(HINSTANCE hInstance, UninstallMode mode, Pages initialPage);

            AppUninstaller()
                : m_theme()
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
            HINSTANCE m_hInstance = nullptr;
            HWND m_hDialog = nullptr;
            Pages m_initialPage = Welcome;
            UninstallMode m_mode = UninstallMode::Full;
            std::list<std::wstring> m_progressStatus;

            const int Layout_DialogWidth = 540;
            const int Layout_DialogHeight = 344;
            const int Layout_Margins = 16;
            const int Layout_ImageWidth = 48;
            const int Layout_ImageTop = 6;
            const int Layout_CaptionHeight = 48;
            const int Layout_TextHeight = 48;
            const int Layout_ButtonWidth = 100;
            const int Layout_ButtonHeight = 32;
            const int Layout_ButtonPadding = 16;

            const wchar_t * Icon_Delete = L"C:\\Windows\\system32\\imageres.dll,-55";
            const wchar_t * Icon_Progress = L"C:\\Windows\\system32\\imageres.dll,-5357";
            const wchar_t * Icon_Error = L"C:\\Windows\\system32\\imageres.dll,-98";
            const wchar_t * Icon_Done = L"C:\\Windows\\system32\\imageres.dll,-1400";

            Theme m_theme;

            std::map<HWND, Gdiplus::RectF> m_designedPositions;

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
            void CenterDialog(HWND hwnd);
            static INT_PTR CALLBACK DialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
            INT_PTR InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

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
            void RefreshProgress();
            std::wstring GetProgressText(int lines = 5) const;
            void SetCurrentProgress(const std::wstring &status);
            void CheckSuccess(bool success);
            void ShowCompletePage();
            void ShowErrorPage(const std::wstring& text);
            void PopulateLanguageMenu();
            void OnSelectLanguage(const std::wstring &localeCode);
            void UpdateDialogTitle();

            void OnInitDialog(HWND hwnd);
            void OnPaint(HWND hwnd, HDC targetDC = nullptr);
            void OnErase(HDC hdc, HWND child);

            void DrawDialog(HDC hdc, RECT clientRect);

            void OnCancel();
            bool CanRemoveCurrentUser() const;
            void OnConfirmUninstall();
            void OnUninstall();
            std::list<std::wstring> ListDir(const std::wstring &path, const std::wstring &mask);
            bool CanDeleteFile(const std::wstring& name);
            bool DeleteFileWithRetry(const std::wstring& name, DWORD timeoutMs);
            bool DeleteFiles(const std::wstring &path);
            bool AutoDeleteSelf(const std::wstring &path, bool deleteFolder);
            void OnDone();
    };
}
