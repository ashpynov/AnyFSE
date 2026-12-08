#include "AppRegister.hpp"

#include <filesystem>
#include <exception>
#include "Logging/LogManager.hpp"
#include "App/Constants.hpp"
#include "Configuration/Config.hpp"
#include "Tools/Autorun.hpp"
#include "Tools/HomeApp.hpp"
#include "Tools/DevMode.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Paths.hpp"
#include "Tools/PriIndexer.hpp"
#include "Tools/Process.hpp"
#include "Tools/Registry.hpp"

namespace AnyFSE::App
{
    namespace c = App::Constants;
    namespace fs = std::filesystem;

    bool IsRegistered()
    {
        return Packages::IsPackageInstalled(Paths::PackageFamilyName());
    }

    bool Register()
    {
        Config::Load();

        {
            const Tools::DevMode developerMode;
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

        Config::Save();

        const std::wstring homeApp = Registry::ReadString(c::GamingHomeAppRegKey, c::GamingHomeAppRegValue);
        if (homeApp == c::LegacyAppUserModelId || homeApp.compare(0, std::size(c::PackageNamePrefix) - 1, c::PackageNamePrefix) == 0)
        {
            if (!Registry::WriteString(c::GamingHomeAppRegKey, c::GamingHomeAppRegValue, Paths::AppUserModelId()))
            {
                SetLastError(ERROR_INSTALL_FAILURE);
                return false;
            }
            try
            {
                Tools::HomeApp::Register(Config::Launcher);
            }
            catch (const std::exception &error)
            {
                LogManager::GetLogger("Register").Error(error, "Cannot register the launcher HomeApp package");
                SetLastError(ERROR_INSTALL_FAILURE);
                return false;
            }
        }
        Autorun::UpdateHidListenerRegistration();
        Process::StartProtocol(c::AnyFseProtocolHidListener);
        return true;
    }
}
