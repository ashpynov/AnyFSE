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
#include "Logging/LogManager.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "App/Constants.hpp"
#include "App/Task/Task.hpp"
#include "Installer/ScheduledTask.hpp"
#include "Installer/UninstallCleanup.hpp"

namespace AnyFSE::Installer
{
    static Logger log = LogManager::GetLogger("Uninstaller");

    void AppUninstaller::Uninstall(UninstallMode mode)
    {
        LogManager::Initialize(Constants::InstallerLogName, LogLevels::Trace, Paths::UserTempPath());
        log.Info("Starting uninstallation, mode %d", (int)mode);

        ScheduledTask::Delete(Constants::AnyFseTaskName);
        ScheduledTask::Delete(Constants::SystemHelperTaskName);
        if (!UninstallCleanup::StopApplications())
            throw Logging::Logger::APIError(GetLastError());

        if (mode == UninstallMode::Full)
            Task::RestoreGamingPC();

        if (mode == UninstallMode::Downgrade)
            Registry::WriteString(Constants::GamingHomeAppRegKey, Constants::GamingHomeAppRegValue, Paths::AppUserModelId());

        if (mode == UninstallMode::Downgrade)
            Packages::RemovePackagesByNamePrefix(Constants::HomeAppPackageNamePrefix, Constants::PackagePublisherId);

        // Remove HomeApp registrations before their files in each base package's LocalState.
        if (mode == UninstallMode::Full)
        {
            Packages::RemovePackagesByNamePrefix(Constants::HomeAppPackageNamePrefix, Constants::PackagePublisherId);
            Packages::RemovePackagesByNamePrefix(Constants::PackageNamePrefix, Constants::PackagePublisherId);
            Packages::RemovePackageForAllUsers(Constants::LegacyPackageFamilyName);
        }

        const bool removeDir = DeleteFiles(Paths::InstallPath());

        Registry::DeleteKey(Constants::UninstallAnyFseRegKey);

        // When replacing this version, the installer owns cleanup after this process exits.
        // Never queue deletion of a path that will contain the new version.
        if (mode == UninstallMode::Full)
            AutoDeleteSelf(Tools::Paths::InstallPath(), removeDir);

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
            ShowErrorPage(Translate(L"uninstallationErrorCaption"), Unicode::to_wstring(e.what()));
            return;
        }
        ShowCompletePage();
    }

}
