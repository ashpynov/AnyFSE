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
#include <string>

#include "App/Constants.hpp"
#include "App/GamingExperience.hpp"
#include "App/Task/Task.hpp"
#include "AppInstaller.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Com.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Installer/ScheduledTask.hpp"
#include "Installer/UninstallCleanup.hpp"
#include "Installer/Admin.hpp"
#include "Installer/UninstallRegistration.hpp"

namespace AnyFSE::Installer
{
    namespace fs = std::filesystem;
    static Logger log = LogManager::GetLogger("Installer");

    bool AppInstaller::EnsureGamingHandheldMode()
    {
        if (GamingExperience::IsGamingHandheld())
            return true;

        TRY(Task::EnableGamingHandheld());
        const bool enabled = GamingExperience::IsGamingHandheld();
        if (!enabled)
        {
            log.Error("Cannot enable Gaming Handheld mode");
            SetLastError(ERROR_INVALID_STATE);
        }
        return enabled;
    }

    bool AppInstaller::OnInstall(const fs::path& path, bool installForAllUsers, const Wizzard::StatusCallback& setStatus)
    {
        if (!Admin::IsRunningAsAdministrator())
        {
            SetLastError(ERROR_ACCESS_DENIED);
            return false;
        }
        bool acseServiceWasInstalled = false;
        const auto CheckSuccess = [&setStatus](bool success)
        {
            if (!success)
            {
                const DWORD error = GetLastError();
                throw Logger::APIError(error ? error : ERROR_INSTALL_FAILURE);
            }
            setStatus(true, L"");
        };

        try
        {
            LogManager::Initialize("AnyFSE.Installer", LogLevels::Trace, Paths::UserTempPath());

            log.Info("Checking Gaming Experience API and Gaming Handheld mode");
            if (!GamingExperience::ApiIsAvailable)
            {
                log.Error("Gaming Experience API is not available");
                return false;
            }

            log.Info("Starting installation of AnyFSE v%s from %ls", APP_VERSION, path.c_str());
            acseServiceWasInstalled = IsInjectorServiceInstalled();

            log.Info("Stopping existing applications");
            setStatus(true, L"installerStopExistingApp");
            CheckSuccess(UninstallCleanup::StopApplications());

            log.Info("Removing the previous installation");
            setStatus(true, L"progressRemoveOldVersion");
            CheckSuccess(DeleteOldVersion());

            log.Info("Enabling Gaming Handheld mode");
            setStatus(true, L"progressEnableGamingHandheld");
            CheckSuccess(EnsureGamingHandheldMode());

            if (IsNeedEnableAsusOptimization())
            {
                log.Info("Restoring the ASUS Optimization service");
                setStatus(true, L"progressRestoreAsusOptimizationService");
                CheckSuccess(EnableAsusOptimization());
            }
            log.Info("Copying installation files to %ls", Paths::InstallPath().c_str());
            setStatus(true, L"progressCopyFiles");
            CheckSuccess(CopyFiles(path, Paths::InstallPath()));

            log.Info("Creating the shared user registration key");
            Registry::CreateKey(App::Constants::AnyFseMachineRegKey, false);
            Registry::CreateKey(App::Constants::AnyFseUsersRegKey, true);

            if (installForAllUsers)
            {
                log.Info("Registering shared uninstall information");
                setStatus(true, L"progressRegisterUninstall");
                RegisterUninstall(true);
            }

            log.Info("Registering user and SYSTEM helper tasks");
            setStatus(true, L"progressRegisterHelperTasks");
            CheckSuccess(ScheduledTask::Register(App::Constants::AnyFseTaskName, Paths::InstallPath())
                && ScheduledTask::Register(App::Constants::SystemHelperTaskName, Paths::InstallPath(), true));

            log.Info("Starting silent registration through the scheduled task");
            setStatus(true, L"progressRegisterPackage");
            CheckSuccess(SUCCEEDED(Elevated::RegisterSilent()));

            if (acseServiceWasInstalled)
            {
                log.Info("Starting the ACSE injector service");
                setStatus(true, L"progressStartAcseInjectorService");
                CheckSuccess(EnableInjectorService());
            }

            log.Info("Starting the background task");
            setStatus(true, L"progressStartBackgroundService");
            CheckSuccess(Elevated::StartBackground());

            log.Info("Installation completed successfully");
            LogManager::DeleteLog();
            return true;
        }
        catch (const std::exception &e)
        {
            log.Error(e, "Installation fail:");
            setStatus(false, L"");

            // Best-effort service recovery after failed update.
            if (acseServiceWasInstalled)
            {
                log.Info("Recovering the ACSE injector service after installation failure");
                EnableInjectorService();
            }

            return false;
        }
    }
}
