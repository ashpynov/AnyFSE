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
#include "Configuration/Config.hpp"
#include "AppInstaller.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Process.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Autorun.hpp"
#include "Tools/Packages.hpp"
#include "Tools/PriIndexer.hpp"
#include "Tools/Elevated.hpp"
#include "AppInstaller/ScheduledTask.hpp"

namespace AnyFSE
{
    namespace fs = std::filesystem;
    static Logger log = LogManager::GetLogger("Installer");

    static void MigrateConfiguration()
    {
        const fs::path configPath = fs::path(Paths::GetConfigPath()) / Constants::AnyFseConfigFile;
        const fs::path legacyConfigPath = fs::path(Paths::GetAppPath()).parent_path() / Constants::LegacyPackageFamilyName
            / Constants::AppLocalStateDirectory / Constants::AnyFseConfigFile;
        if (!fs::exists(configPath) && fs::is_regular_file(legacyConfigPath))
        {
            fs::create_directories(configPath.parent_path());
            fs::copy_file(legacyConfigPath, configPath);
        }
    }

    static bool RegisterBasePackage(const fs::path &installRoot)
    {
        const fs::path packageRoot(Paths::GetBaseAppPath());
        const fs::path manifestPath = packageRoot / Constants::AppxManifestFile;
        const std::wstring packageName = Paths::GetPackageName();

        // Unregister before rewriting files; the package root is inside its own LocalState.
        Packages::RemovePackage(Paths::GetPackageFamilyName(), true);
        fs::create_directories(packageRoot);
        Packages::CreateLink(packageRoot / Constants::AnyFseExe, installRoot / Constants::AnyFseExe);
        Packages::CreateLink(packageRoot / Constants::AssetsDirectory, installRoot / Constants::AssetsDirectory);
        Packages::WriteManifest(installRoot / Constants::AppxManifestFile, manifestPath, packageName);

        const fs::path indexPath = packageRoot / Constants::ResourceIndexFile;
        fs::remove(indexPath);
        Tools::PriIndexer::WriteAssets(indexPath, packageName);
        return Packages::InstallPackage(manifestPath.wstring(), packageRoot.wstring());
    }

    void AppInstaller::DetectInstallMode(bool autoUpdate)
    {
        const bool hasPackageDirectory = fs::is_directory(Paths::GetBaseAppPath());
        const bool hasInstallDirectory = fs::is_directory(Paths::GetInstallPath());
        const bool hasLegacyPackage = !hasPackageDirectory && (Packages::IsPackageInstalled(Constants::LegacyPackageFamilyName)
            || Packages::IsPackageInstalled(Constants::LegacyPackageFamilyName, true));

        m_registerOnly = !hasPackageDirectory && !hasLegacyPackage && hasInstallDirectory;
        m_isUpdate = !m_registerOnly && (autoUpdate || hasPackageDirectory || hasLegacyPackage);
    }

    bool AppInstaller::OnInstall()
    {
        // Keep the package data directory unlocked while Windows registers the package.
        // LogManager::Initialize(Constants::InstallerLogName, LogLevels::Trace, Paths::GetLogsPath());

        bool acseServiceWasRunning = false;
        fs::path path;
        m_progressStatus.clear();

        try
        {
            // Silent installation follows the same detection rules as the interactive installer.
            DetectInstallMode(m_isUpdate);
            if (!GamingExperience::ApiIsAvailable)
            {
                log.Error("Gaming Experience API is not available");
                return false;
            }

            if (!m_registerOnly && !GamingExperience::IsGamingHandheld()
                && (!GamingExperience::EnableGamingHandheld() || !GamingExperience::IsGamingHandheld()))
            {
                log.Error("Cannot enable Gaming Handheld mode");
                return false;
            }

            if (m_hDialog)
                ShowProgressPage();
            Sleep(1);

            if (!m_registerOnly)
            {
                path = fs::path(Paths::GetUserTempPath()) / Constants::TempInstallDirName;
                if (fs::exists(path))
                    fs::remove_all(path);

                log.Info("Starting Installation AnyFSE v%s to %s", APP_VERSION, path.string().c_str());
                acseServiceWasRunning = IsInjectorServiceRun();

#ifdef OFFLINE_INSTALLER
                SetCurrentProgress(Translate(L"progressUnpackFiles"));
                CheckSuccess(ExtractEmbeddedZip(path));
#else
                SetCurrentProgress(Translate(L"progressDownloadFiles"));
                CheckSuccess(DownloadFiles(path));
#endif

                SetCurrentProgress(Translate(L"installerStopExistingApp"));
                CheckSuccess(DisableInjectorService() && Process::KillAllByName(Constants::AnyFseExe));
            }

            MigrateConfiguration();
            Config::Load();

            const std::wstring installPath = Paths::GetInstallPath();
            if (!m_registerOnly)
            {
                const std::wstring oldPath = Registry::ReadString(registryPath, L"InstallLocation");
                if (!oldPath.empty())
                {
                    SetCurrentProgress(Translate(L"progressRemoveOldVersion"));
                    DeleteOldVersion();
                    CheckSuccess(true);
                }

                if (IsNeedEnableAsusOptimization())
                {
                    SetCurrentProgress(Translate(L"progressRestoreAsusOptimizationService"));
                    CheckSuccess(EnableAsusOptimization());
                }

                CopyFiles(path, installPath);
            }

            SetCurrentProgress(Translate(L"progressInstallPackage"));
            CheckSuccess(RegisterBasePackage(installPath));
            Packages::RemovePackage(Constants::LegacyPackageFamilyName, true);
            Config::Save();

            if (!m_registerOnly)
            {
                RegisterUninstall();
                ToolsEx::ScheduledTask::RegisterAnyFSETask(installPath);
            }

            const std::wstring homeApp = Registry::ReadString(Constants::GamingHomeAppRegKey, Constants::GamingHomeAppRegValue);
            if (homeApp == Constants::LegacyAppUserModelId || homeApp.compare(0,
                std::size(Constants::PackageNamePrefix) - 1, Constants::PackageNamePrefix) == 0)
            {
                Registry::WriteString(Constants::GamingHomeAppRegKey, Constants::GamingHomeAppRegValue, Paths::GetAppUserModelId());
                SetCurrentProgress(Translate(L"progressRegisterLauncher"));
                CheckSuccess(Elevated::Call(Constants::ElevatedRegisterHomeApp));
            }

            if (acseServiceWasRunning)
            {
                SetCurrentProgress(Translate(L"progressStartAcseInjectorService"));
                CheckSuccess(EnableInjectorService());
            }

            SetCurrentProgress(Translate(L"progressCleanupFiles"));
            CheckSuccess(true);
            Autorun::UpdateHidListenerRegistration();
            Process::StartProtocol(Constants::AnyFseProtocolHidListener);

            if (m_hDialog)
                ShowCompletePage();

            if (!m_registerOnly && fs::exists(path))
                fs::remove_all(path);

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
                EnableInjectorService();

            return false;
        }
    }
}
