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
#include "AppUninstaller.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Com.hpp"
#include "Installer/Constants.hpp"
#include "Tools/Elevated.hpp"
#include "App/Constants.hpp"
#include "App/Task/Task.hpp"
#include "Installer/ScheduledTask.hpp"
#include "Installer/UninstallCleanup.hpp"

namespace AnyFSE::Installer
{
    namespace c = App::Constants;

    static Logger log = LogManager::GetLogger("Uninstaller");

    UninstallMode SelectUninstallMode(bool hasUserEntry, bool update, bool version1, bool removeAll)
    {
        if (removeAll) return UninstallMode::Full;
        if (update) return version1 ? UninstallMode::Update : UninstallMode::Downgrade;
        return hasUserEntry ? UninstallMode::CurrentUser : UninstallMode::Full;
    }

    void AppUninstaller::Uninstall(UninstallMode mode, const Wizzard::StatusCallback& setStatus)
    {
        LogManager::Initialize("AnyFSE.Installer", LogLevels::Trace, Paths::UserTempPath());
        log.Info("Starting uninstallation, mode %d", (int)mode);
        const auto CheckSuccess = [&setStatus](bool success)
        {
            const DWORD error = success ? ERROR_SUCCESS : GetLastError();
            setStatus(success, L"");
            if (!success)
                throw Logger::APIError(error ? error : ERROR_INSTALL_FAILURE);
        };

        if (mode == UninstallMode::CurrentUser)
        {
            setStatus(true, L"installerStopExistingApp");
            UninstallCleanup::StopBackground();
            CheckSuccess(true);
            setStatus(true, L"progressRemoveLauncherRegistration");
            CheckSuccess(Packages::RemovePackage(Paths::HomeAppPackageFamilyName()));
            setStatus(true, L"progressRemoveAnyFSERegistration");
            CheckSuccess(Packages::RemovePackage(Paths::PackageFamilyName()) && Elevated::RevokeEscalated());
            setStatus(true, L"progressRemoveUninstallRegistration");
            Registry::DeleteKey(Constants::UninstallUserAnyFseRegKey);
            Registry::DeleteValue(c::AnyFseUsersRegKey, Paths::UserId());
            m_cleanupShared = !Registry::KeyExists(c::UninstallAnyFseRegKey) && !Registry::HasValues(c::AnyFseUsersRegKey);
            CheckSuccess(true);
            log.Info("Current user uninstallation completed");
            LogManager::DeleteLog();
            return;
        }

        setStatus(true, L"progressDeleteHelperTasks");
        ScheduledTask::Delete(c::AnyFseTaskName);
        ScheduledTask::Delete(c::SystemHelperTaskName);
        CheckSuccess(true);

        setStatus(true, L"installerStopExistingApp");
        CheckSuccess(UninstallCleanup::StopApplications());

        if (mode == UninstallMode::Downgrade)
        {
            setStatus(true, L"progressRemoveLauncherRegistration");
            Registry::WriteString(c::GamingHomeAppRegKey, c::GamingHomeAppRegValue, Paths::AppUserModelId());
            Packages::RemovePackagesByNamePrefix(c::HomeAppPackageNamePrefix, c::PackagePublisherId);
            CheckSuccess(true);
        }

        // Remove HomeApp registrations before their files in each base package's LocalState.
        if (mode == UninstallMode::Full)
        {
            Registry::DeleteKey(c::AnyFseMachineRegKey);
            setStatus(true, L"progressRestorePCMode");
            TRY(Task::RestoreGamingPC());
            CheckSuccess(true);

            setStatus(true, L"progressRemoveLauncherRegistration");
            Packages::RemovePackagesByNamePrefix(c::HomeAppPackageNamePrefix, c::PackagePublisherId);
            CheckSuccess(true);

            setStatus(true, L"progressRemoveAnyFSERegistration");
            Packages::RemovePackagesByNamePrefix(c::PackageNamePrefix, c::PackagePublisherId);
            CheckSuccess(true);
        }

        setStatus(true, L"progressRemoveAnyFSEFiles");
        const bool removeDir = DeleteFiles(Paths::InstallPath());
        CheckSuccess(removeDir);

        if (mode == UninstallMode::Full)
        {
            setStatus(true, L"progressRemoveUninstallRegistration");
            Registry::DeleteKey(c::UninstallAnyFseRegKey);
            CheckSuccess(true);
        }

        // When replacing this version, the installer owns cleanup after this process exits.
        // Never queue deletion of a path that will contain the new version.
        if (mode == UninstallMode::Full)
        {
            setStatus(true, L"progressRegisterUninstallCleanup");
            CheckSuccess(AutoDeleteSelf(Paths::InstallPath(), removeDir));
        }

        log.Info("Uninstallation completed");
        if (mode == UninstallMode::Full)
            LogManager::DeleteLog();
    }

    bool AppUninstaller::FinishCleanup()
    {
        if (m_uiPending && !DeleteFileWithRetry((Paths::InstallPath() / c::AnyFseUiDll).native(), 10000)) return false;
        if (!m_cleanupShared) return true;
        m_cleanupShared = false;
        return SUCCEEDED(Elevated::CleanupShared());
    }
}
