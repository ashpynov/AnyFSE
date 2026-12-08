#include "AppRegister.hpp"

#include <filesystem>
#include "App/Constants.hpp"
#include "Configuration/Config.hpp"
#include "Tools/HomeApp.hpp"
#include "Tools/DevModeScope.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Paths.hpp"
#include "Tools/PriIndexer.hpp"
#include "Tools/Registry.hpp"
#include "Installer/UninstallRegistration.hpp"

namespace AnyFSE::Installer
{
    namespace c = App::Constants;
    namespace fs = std::filesystem;

    bool IsRegistered()
    {
        return Packages::IsPackageInstalled(Paths::PackageFamilyName());
    }

    bool Register(bool startBackground)
    {
        Config::Load();
        Config::LoadLauncherInfo();

        {
            const Tools::DevModeScope developerMode;
            const fs::path manifestPath = Paths::PackagePath() / c::AppxManifestFile;
            const std::wstring packageName = Paths::PackageName();
            fs::create_directories(Paths::PackagePath());
            Packages::CreateLink(Paths::InstallPath(), c::AnyFseExe, Paths::PackagePath());
            Packages::CreateLink(Paths::InstallPath(), c::AssetsDirectory, Paths::PackagePath());
            Packages::WriteManifest(Paths::InstallPath() / c::AppxManifestFile, manifestPath, packageName);
            const fs::path indexPath = Paths::PackagePath() / c::ResourceIndexFile;
            Tools::PriIndexer::IndexAssets(indexPath, packageName);
            if (!Packages::InstallPackage(manifestPath, Paths::PackagePath()) || !IsRegistered())
            {
                SetLastError(ERROR_INSTALL_FAILURE);
                return false;
            }
        }

        const std::wstring homeApp = Registry::ReadString(c::GamingHomeAppRegKey, c::GamingHomeAppRegValue);
        const bool selectedNative = !homeApp.empty() && L"@" + homeApp == Config::Launcher.IconFile;
        if (!selectedNative
            && (homeApp == c::LegacyAppUserModelId || homeApp.compare(0, std::size(c::PackageNamePrefix) - 1, c::PackageNamePrefix) == 0))
        {
            Registry::WriteString(c::GamingHomeAppRegKey, c::GamingHomeAppRegValue, Paths::AppUserModelId());
            if (!Config::Launcher.Name.empty() && !Config::Launcher.IconFile.empty())
                Tools::HomeApp::Register(Config::Launcher);
        }
        if (!Registry::KeyExists(c::UninstallAnyFseRegKey))
        {
            RegisterUninstall(false);
        }
        Registry::WriteString(c::AnyFseUsersRegKey, Paths::UserId(), Paths::AppPath());
        if (startBackground) Elevated::StartBackground();
        return true;
    }
}
