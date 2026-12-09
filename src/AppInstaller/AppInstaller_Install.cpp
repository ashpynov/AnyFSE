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
#include "AppElevated/AppElevated.hpp"
#include "AppInstaller.hpp"
#include "InstallMode.hpp"
#include "AppRegister/AppRegister.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Process.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Unicode.hpp"
#include "AppInstaller/ScheduledTask.hpp"

namespace AnyFSE
{
    namespace fs = std::filesystem;
    static Logger log = LogManager::GetLogger("Installer");

    static void StopBackground()
    {
        const HWND window = FindWindow(Constants::BackgroundWindowClass, nullptr);
        if (!window)
            return;

        DWORD processId = 0;
        const DWORD threadId = GetWindowThreadProcessId(window, &processId);
        if (!threadId)
            return;

        const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, processId);
        if (PostThreadMessage(threadId, WM_QUIT, 0, 0) && process)
            WaitForSingleObject(process, 5000);
        if (process)
            CloseHandle(process);
    }

    static void MigrateConfiguration()
    {
        const fs::path configPath = Paths::ConfigPath() / Constants::AnyFseConfigFile;
        const fs::path legacyConfigPath = Paths::AppPath().parent_path() / Constants::LegacyPackageFamilyName
            / Constants::AppLocalStateDirectory / Constants::AnyFseConfigFile;
        if (!fs::exists(configPath) && fs::is_regular_file(legacyConfigPath))
        {
            fs::create_directories(configPath.parent_path());
            fs::copy_file(legacyConfigPath, configPath);
        }
    }

    void AppInstaller::DetectInstallMode(bool autoUpdate)
    {
        const bool isRegistered = App::IsRegistered();
        const bool hasSystemHelperTask = ToolsEx::ScheduledTask::Exists(Constants::SystemHelperTaskName);
        const std::wstring installedVersion = Registry::ReadString(registryPath, Constants::UninstallDisplayVersionRegValue);

        const Installer::InstallMode mode = Installer::SelectInstallMode(isRegistered, hasSystemHelperTask, autoUpdate,
            installedVersion, Unicode::to_wstring(VER_DISPLAY_VERSION_STR));
        m_registerOnly = mode == Installer::InstallMode::RegisterOnly;
        m_isUpdate = mode == Installer::InstallMode::Update;
    }

    bool AppInstaller::OnInstall()
    {
        bool acseServiceWasRunning = false;
        fs::path path;
        m_progressStatus.clear();

        try
        {
            LogManager::Initialize(Constants::InstallerLogName, LogLevels::Trace, Paths::UserTempPath());

            if (!GamingExperience::ApiIsAvailable)
            {
                log.Error("Gaming Experience API is not available");
                return false;
            }
            if (!GamingExperience::IsGamingHandheld()
                && (!AppElevated::EnableGamingHandheld() || !GamingExperience::IsGamingHandheld()))
            {
                log.Error("Cannot enable Gaming Handheld mode");
                return false;
            }

            if (m_hDialog)
                ShowProgressPage();
            Sleep(1);

            path = Paths::UserTempPath() / Constants::TempInstallDirName;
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
            StopBackground();
            const std::wstring taskProcesses = std::wstring(Constants::TaskExe) + L";" + Constants::LegacyElevatedExe;
            CheckSuccess(DisableInjectorService() && Process::KillAllByName(taskProcesses) && Process::KillAllByName(Constants::AnyFseExe));

            MigrateConfiguration();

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

            CopyFiles(path, Paths::InstallPath());
            RegisterUninstall();
            ToolsEx::ScheduledTask::Register(Constants::AnyFseTaskName, Paths::InstallPath(), Constants::AnyFseTaskArgument);
            ToolsEx::ScheduledTask::Register(Constants::SystemHelperTaskName, Paths::InstallPath(), Constants::SystemHelperTaskArguments, true);

            if (App::IsRegistered())
            {
                // Updates preserve this package; unregister before rewriting its external root in LocalState.
                SetCurrentProgress(Translate(L"progressRegisterPackage"));
                CheckSuccess(Packages::RemovePackage(Paths::PackageFamilyName(), true));
            }
            SetCurrentProgress(Translate(L"progressRegisterPackage"));
            CheckSuccess(App::Register());
            Packages::RemovePackage(Constants::LegacyPackageFamilyName, true);

            if (acseServiceWasRunning)
            {
                SetCurrentProgress(Translate(L"progressStartAcseInjectorService"));
                CheckSuccess(EnableInjectorService());
            }

            SetCurrentProgress(Translate(L"progressCleanupFiles"));
            CheckSuccess(true);

            if (m_hDialog)
                ShowCompletePage();

            if (fs::exists(path))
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
