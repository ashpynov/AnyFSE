#pragma once

#include <atomic>
#include <memory>
#include <thread>
#include "FluentDesign/Dialog.hpp"
#include "FluentDesign/Button.hpp"
#include "FluentDesign/Static.hpp"

namespace AnyFSE::Configuration { struct LauncherConfig; }

namespace AnyFSE::App::AppSettings::Settings
{
    class LauncherProgressDialog : public FluentDesign::Dialog
    {
    public:
        LauncherProgressDialog();
        ~LauncherProgressDialog();
        INT_PTR Show(HWND settingsDialog, const Configuration::LauncherConfig &launcher);

    private:
        class Indicator : public FluentDesign::Button
        {
        public:
            explicit Indicator(FluentDesign::Theme &theme) : Button(theme) {}
            void LoadIcon(const std::wstring &path);

        private:
            std::unique_ptr<Gdiplus::Bitmap> m_icon;
            void DrawButton(HWND hwnd, HDC hdc, RECT rect) override;
        };

        RECT m_settingsBounds{};
        std::wstring m_launcherIconPath;
        Indicator m_spinner;
        FluentDesign::Static m_text;
        std::atomic<bool> m_complete = false;
        std::thread m_worker;

        void Create() override;
        SIZE GetDialogDesignSize() override { return {384, 104}; }
        BOOL OnInitDialog(HWND hwnd) override;
        INT_PTR InstanceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;
        void OnOK() override {}
        void OnCancel() override {}
    };
}
