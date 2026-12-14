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
#include <exception>
#include "AppUninstaller.hpp"
#include "Installer/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Com.hpp"
#include "Installer/Admin.hpp"
#include "Tools/Elevated.hpp"
#include "App/Constants.hpp"
#include "App/Task/Task.hpp"
#include "Installer/ScheduledTask.hpp"
#include "Installer/UninstallCleanup.hpp"

namespace AnyFSE::Installer
{
    namespace c = App::Constants;

    static Logger log = LogManager::GetLogger("Uninstaller");

    bool AppUninstaller::CanRemoveCurrentUser() const
    {
        try
        {
            if (!Packages::IsPackageInstalled(Paths::PackageFamilyName()))
                return false;

            const HRESULT count = Elevated::CountInstallations();
            if (FAILED(count))
                log.Error("Cannot count installations: 0x%08lX", (unsigned long)count);
            return count >= 2;
        }
        catch (const std::exception &error)
        {
            log.Error(error, "Cannot check current user registration");
            return false;
        }
    }

    void AppUninstaller::OnConfirmUninstall()
    {
        if (m_mode == UninstallMode::Full && m_currentUserRadio.GetCheck())
            m_mode = UninstallMode::CurrentUser;

        if (m_mode == UninstallMode::Full && !Admin::IsRunningAsAdministrator())
        {
            const DWORD error = Admin::RestartElevated(Constants::RemoveAllArgument, m_hDialog);
            if (error == ERROR_SUCCESS)
                OnDone();
            else
                ShowPermissionError();
            return;
        }
        OnUninstall();
    }

    void AppUninstaller::Uninstall(UninstallMode mode)
    {
        m_mode = mode;
        m_progressStatus.clear();
        if (!m_hDialog)
            Tools::Localization::InitializeFromLocales();
        LogManager::Initialize("AnyFSE.Installer", LogLevels::Trace, Paths::UserTempPath());
        log.Info("Starting uninstallation, mode %d", (int)mode);
        if (m_hDialog)
            ShowProgressPage();

        if (mode == UninstallMode::CurrentUser)
        {
            SetCurrentProgress(Translate(L"progressRemoveLauncherRegistration"));
            CheckSuccess(Packages::RemovePackage(Paths::HomeAppPackageFamilyName()));
            SetCurrentProgress(Translate(L"progressRemoveAnyFSERegistration"));
            CheckSuccess(Packages::RemovePackage(Paths::PackageFamilyName()));
            log.Info("Current user uninstallation completed");
            LogManager::DeleteLog();
            return;
        }

        SetCurrentProgress(Translate(L"progressDeleteHelperTasks"));
        ScheduledTask::Delete(c::AnyFseTaskName);
        ScheduledTask::Delete(c::SystemHelperTaskName);
        CheckSuccess(true);

        SetCurrentProgress(Translate(L"installerStopExistingApp"));
        CheckSuccess(UninstallCleanup::StopApplications());

        if (mode == UninstallMode::Downgrade)
        {
            SetCurrentProgress(Translate(L"progressRemoveLauncherRegistration"));
            if (!Registry::WriteString(c::GamingHomeAppRegKey, c::GamingHomeAppRegValue, Paths::AppUserModelId()))
                CheckSuccess(false);
            Packages::RemovePackagesByNamePrefix(c::HomeAppPackageNamePrefix, c::PackagePublisherId);
            CheckSuccess(true);
        }

        // Remove HomeApp registrations before their files in each base package's LocalState.
        if (mode == UninstallMode::Full)
        {
            SetCurrentProgress(Translate(L"progressRestorePCMode"));
            TRY(Task::RestoreGamingPC());
            CheckSuccess(true);

            SetCurrentProgress(Translate(L"progressRemoveLauncherRegistration"));
            Packages::RemovePackagesByNamePrefix(c::HomeAppPackageNamePrefix, c::PackagePublisherId);
            CheckSuccess(true);

            SetCurrentProgress(Translate(L"progressRemoveAnyFSERegistration"));
            Packages::RemovePackagesByNamePrefix(c::PackageNamePrefix, c::PackagePublisherId);
            CheckSuccess(true);
        }

        SetCurrentProgress(Translate(L"progressRemoveAnyFSEFiles"));
        const bool removeDir = DeleteFiles(Paths::InstallPath());
        CheckSuccess(removeDir);

        SetCurrentProgress(Translate(L"progressRemoveUninstallRegistration"));
        CheckSuccess(Registry::DeleteKey(Constants::UninstallAnyFseRegKey));

        // When replacing this version, the installer owns cleanup after this process exits.
        // Never queue deletion of a path that will contain the new version.
        if (mode == UninstallMode::Full)
        {
            SetCurrentProgress(Translate(L"progressRegisterUninstallCleanup"));
            CheckSuccess(AutoDeleteSelf(Paths::InstallPath(), removeDir));
        }

        log.Info("Uninstallation completed");
        if (mode == UninstallMode::Full)
            LogManager::DeleteLog();
    }

    void AppUninstaller::OnUninstall()
    {
        try
        {
            Uninstall(m_mode);
        }
        catch(const std::exception& e)
        {
            log.Error(e, "Uninstallation failed");
            ShowErrorPage(GetProgressText(4) + Unicode::to_wstring(e.what()));
            return;
        }
        ShowCompletePage();
    }

}
