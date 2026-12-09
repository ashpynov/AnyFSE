#include "HomeApp.hpp"

#include <windows.h>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

#include "App/Constants.hpp"
#include "Configuration/Config.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Packages.hpp"
#include "Tools/DevMode.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Icon.hpp"
#include "Tools/GdiPlus.hpp"
#include "Tools/PriIndexer.hpp"

#pragma comment(lib, "gdiplus.lib")



namespace AnyFSE::Tools::HomeApp
{
    namespace fs = std::filesystem;
    struct HomeAppLogo
    {
        const wchar_t *FileName;
        int LogoSize;
        int CanvasSize;
        bool HasAlternateForms = false;
    };

    static constexpr HomeAppLogo HomeAppLogos[] = {
        { L"StoreLogo.png", 50, 50 },
        { L"Square150x150Logo.png", 110, 150 },
        { L"Square44x44Logo.png", 44, 44, true }
    };

    static Logger log = LogManager::GetLogger("HomeApp");

    static void GenerateLogos(const Configuration::LauncherConfig &launcher, const fs::path &assetsRoot)
    {
        std::unique_ptr<Gdiplus::GdiPlusScope> gdippScope;
        std::unique_ptr<Gdiplus::Bitmap> source;

        bool extracted = false;
        try
        {
            gdippScope.reset(new Gdiplus::GdiPlusScope());
            source.reset(Icon::LoadBitmapFromIcon(launcher.IconFile));
            extracted = source && source->GetLastStatus() == Gdiplus::Ok && source->GetWidth() && source->GetHeight();
        }
        catch (const std::exception &error)
        {
            log.Warn(error, "Cannot extract Launcher image; using the AnyFSE PNG asset");
        }

        const fs::path defaultsRoot = Paths::InstallPath() / Constants::AssetsDirectory;
        for (const HomeAppLogo &logo : HomeAppLogos)
        {
            const fs::path destination = assetsRoot / logo.FileName;
            if (extracted)
            {
                try
                {
                    Icon::SaveLogo(*source, logo.LogoSize, destination, logo.CanvasSize);
                    continue;
                }
                catch (const std::exception &error)
                {
                    log.Warn(error, "Cannot generate %s; using the AnyFSE PNG asset", Unicode::to_string(logo.FileName).c_str());
                }
            }
            fs::copy_file(defaultsRoot / logo.FileName, destination, fs::copy_options::overwrite_existing);
        }
    }

    static void GenerateResourceIndex(const fs::path &homeAppPackageRoot, const std::wstring &packageName)
    {
        std::vector<PriIndexer::PngResource> resources;
        for (const HomeAppLogo &logo : HomeAppLogos)
        {
            const std::wstring path = (fs::path(Constants::AssetsDirectory) / logo.FileName).generic_wstring();
            resources.push_back({ path, path });
            if (logo.HasAlternateForms)
            {
                resources.push_back({ path, path, PriIndexer::AlternateForm::Unplated });
                resources.push_back({ path, path, PriIndexer::AlternateForm::LightUnplated });
            }
        }
        const fs::path indexPath = homeAppPackageRoot / Constants::ResourceIndexFile;
        // Replace the previous file rather than truncating a PRI that Windows may have mapped.
        fs::remove(indexPath);
        PriIndexer::Write(indexPath, packageName, resources);
    }

    bool IsAnyFSE(const std::wstring &appUserModelId)
    {
        return appUserModelId == Constants::LegacyAppUserModelId
            || appUserModelId.compare(0, std::size(Constants::PackageNamePrefix) - 1, Constants::PackageNamePrefix) == 0;
    }

    void Register(const Configuration::LauncherConfig &launcher) noexcept
    {
        try
        {

            const std::wstring packageName = std::wstring(Constants::HomeAppPackageNamePrefix) + Paths::UserId();
            const std::wstring packageFamilyName = packageName + L"_" + Constants::PackagePublisherId;

            if (launcher.Type == LauncherType::Native || launcher.Type == LauncherType::None)
            {
                Packages::RemovePackage(packageFamilyName);
                return;
            }

            const Tools::DevMode developerMode;
            const fs::path homeAppAssetsRoot = Paths::HomeAppPath() / Constants::AssetsDirectory;
            const fs::path manifestPath = Paths::HomeAppPath() / Constants::AppxManifestFile;
            const std::wstring displayName = launcher.Name.empty() ? L"AnyFSE" : launcher.Name;

            Packages::RemovePackage(packageFamilyName, true);
            fs::create_directories(homeAppAssetsRoot);
            Packages::CreateLink(Paths::InstallPath(), Constants::AnyFseExe, Paths::HomeAppPath());
            Packages::WriteManifest(Paths::InstallPath() / Constants::HomeAppManifestTemplateFile, manifestPath, packageName, displayName);
            GenerateLogos(launcher, homeAppAssetsRoot);
            GenerateResourceIndex(Paths::HomeAppPath(), packageName);
            fs::copy_file(Paths::InstallPath() / Constants::CustomCapabilityFile, Paths::HomeAppPath() / Constants::CustomCapabilityFile,
                fs::copy_options::overwrite_existing);

            if (!Packages::InstallPackage(manifestPath, Paths::HomeAppPath()))
                throw std::runtime_error("HomeApp package registration failed");

            const std::wstring appUserModelId = packageFamilyName + L"!" + Constants::PackageApplicationId;
            Registry::WriteString(Constants::GamingHomeAppRegKey, Constants::GamingHomeAppRegValue, appUserModelId);

            log.Info("Registered HomeApp: %s", Unicode::to_string(appUserModelId).c_str());
        }
        catch(const std::exception& e)
        {
            log.Error(e, "Registration failed");
        }
        catch (...)
        {
            log.Error("Registration failed");
        }
    }
}
