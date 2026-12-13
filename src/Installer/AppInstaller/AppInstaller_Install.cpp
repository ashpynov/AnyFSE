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
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Unicode.hpp"
#include "Installer/ScheduledTask.hpp"
#include "Installer/UninstallCleanup.hpp"

namespace AnyFSE::Installer
{
    namespace fs = std::filesystem;
    static Logger log = LogManager::GetLogger("Installer");

    bool AppInstaller::OnInstall()
    {
        bool acseServiceWasRunning = false;
        fs::path path;
        m_progressStatus.clear();

        try
        {
            LogManager::Initialize(Constants::InstallerLogName, LogLevels::Trace, Paths::UserTempPath());

            log.Info("Checking Gaming Experience API and Gaming Handheld mode");
            if (!GamingExperience::ApiIsAvailable)
            {
                log.Error("Gaming Experience API is not available");
                return false;
            }
            if (!GamingExperience::IsGamingHandheld()
                && (FAILED(Task::EnableGamingHandheld()) || !GamingExperience::IsGamingHandheld()))
            {
                log.Error("Cannot enable Gaming Handheld mode");
                return false;
            }

            if (m_hDialog)
                ShowProgressPage();
            Sleep(1);

            path = Paths::UserTempPath() / Constants::TempInstallDirName;
            log.Info("Preparing installation temporary directory: %ls", path.c_str());
            if (fs::exists(path))
                fs::remove_all(path);

            log.Info("Starting Installation AnyFSE v%s to %s", APP_VERSION, path.string().c_str());
            acseServiceWasRunning = IsInjectorServiceRun();

#ifdef OFFLINE_INSTALLER
            log.Info("Unpacking installation files");
            SetCurrentProgress(Translate(L"progressUnpackFiles"));
            CheckSuccess(ExtractEmbeddedZip(path));
#else
            log.Info("Downloading installation files");
            SetCurrentProgress(Translate(L"progressDownloadFiles"));
            CheckSuccess(DownloadFiles(path));
#endif
            log.Info("Stopping existing applications");
            SetCurrentProgress(Translate(L"installerStopExistingApp"));
            CheckSuccess(UninstallCleanup::StopApplications());

            log.Info("Migrating configuration from previous AnyFSE packages");
            MigrateConfig(Paths::ConfigPath().parent_path().parent_path(), Paths::ConfigPath());

            log.Info("Removing the legacy package");
            Packages::RemovePackage(Constants::LegacyPackageFamilyName, true);

            const std::wstring oldPath = Registry::ReadString(registryPath, L"InstallLocation");
            if (!oldPath.empty())
            {
                log.Info("Removing the previous installation: %ls", oldPath.c_str());
                SetCurrentProgress(Translate(L"progressRemoveOldVersion"));
                CheckSuccess(DeleteOldVersion());
                // A full uninstall of a legacy version can restore the original device form.
                if (!GamingExperience::IsGamingHandheld()
                    && (FAILED(Task::EnableGamingHandheld()) || !GamingExperience::IsGamingHandheld()))
                    throw std::runtime_error("Cannot enable Gaming Handheld mode after removing the previous installation");
            }

            if (IsNeedEnableAsusOptimization())
            {
                log.Info("Restoring the ASUS Optimization service");
                SetCurrentProgress(Translate(L"progressRestoreAsusOptimizationService"));
                CheckSuccess(EnableAsusOptimization());
            }
            log.Info("Copying installation files to %ls", Paths::InstallPath().c_str());
            SetCurrentProgress(Translate(L"progressCopyFiles"));
            CheckSuccess(CopyFiles(path, Paths::InstallPath()));

            log.Info("Registering uninstall information");
            SetCurrentProgress(Translate(L"progressRegisterUninstall"));
            CheckSuccess(RegisterUninstall());

            log.Info("Registering user and SYSTEM helper tasks");
            SetCurrentProgress(Translate(L"progressRegisterHelperTasks"));
            CheckSuccess( ScheduledTask::Register(Constants::AnyFseTaskName, Paths::InstallPath())
                && ScheduledTask::Register(Constants::SystemHelperTaskName, Paths::InstallPath(), true));

            log.Info("Starting silent registration through the scheduled task");
            SetCurrentProgress(Translate(L"progressRegisterPackage"));
            CheckSuccess(SUCCEEDED(Elevated::RegisterSilent()));

            if (acseServiceWasRunning)
            {
                log.Info("Starting the ACSE injector service");
                SetCurrentProgress(Translate(L"progressStartAcseInjectorService"));
                CheckSuccess(EnableInjectorService());
            }

            log.Info("Starting the background task");
            SetCurrentProgress(Translate(L"progressStartBackgroundService"));
            CheckSuccess(Elevated::StartBackground());

            if (m_hDialog)
                ShowCompletePage();

            log.Info("Cleaning up installation temporary files");
            if (fs::exists(path))
                fs::remove_all(path);

            log.Info("Installation completed successfully");
            LogManager::DeleteLog();
            return true;
        }
        catch (const std::exception &e)
        {
            log.Error(e, "Installation fail:");
            if (m_hDialog)
                ShowErrorPage(Translate(L"installationErrorCaption"), GetProgressText(4) + Unicode::to_wstring(e.what()));

            // Best-effort service recovery after failed update.
            if (acseServiceWasRunning)
            {
                log.Info("Recovering the ACSE injector service after installation failure");
                EnableInjectorService();
            }

            return false;
        }
    }
}
