#include <filesystem>
#include <string>

#include "Options/Options.hpp"
#include "App/CmdLine.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Process.hpp"
#include "Tools/Paths.hpp"
#include "Tools/HomeApp.hpp"
#include "Tools/Packages.hpp"
#include "Logging/LogManager.hpp"
#include "Configuration/Config.hpp"
#include "App/Launchers.hpp"
#include "App/GamingExperience.hpp"
#include "App/Constants.hpp"
#include "App/App.hpp"
#include "Ally/Handlers.hpp"
#include "Ally/Ally.hpp"

namespace AnyFSE::App::CmdLine
{
    static Logger log = LogManager::GetLogger("CmdLine");

    bool AsSettings()
    {
        // no gamingapp:/// protocol specified
        if (opt::Empty())
        {
            return true;
        }
        // Settings or Config is not exists
        //
        if (!Config::IsConfigured())
        {
            return true;
        }

        if (opt::Settings())
            return true;

        // or Launcher == None or Launcher == Xbox
        if (Config::Launcher.Type == LauncherType::None
         || Config::Launcher.Type == LauncherType::Native)
        {
            return true;
        }

        // Registry != AnyFSE
        const std::wstring selectedApp = Registry::ReadString(
            Constants::GamingHomeAppRegKey,
            Constants::GamingHomeAppRegValue);

        if (!HomeApp::IsAnyFSE(selectedApp))
        {
            return true;
        }

        if (Config::Launcher.StartCommand.find(L"://") == std::wstring::npos)
        {
            namespace fs = std::filesystem;
            if (!fs::exists(Config::Launcher.StartCommand))
            {
                log.Warn("Launcher file is unavailable; opening settings");
                return true;
            }
        }

        return false;
    }

    bool Launcher(int &result)
    {
        if (!opt::Launcher())
            return false;
        Launchers::StartLauncher(false);
        result = 0;
        return true;
    }

    bool AdminApps(int &result)
    {
        if (!opt::AdminApps())
            return false;
        Launchers::LaunchStartupApps(true);
        result = 0;
        return true;
    }

    bool Background(int& result)
    {
        if (!opt::Background())
        {
            return false;
        }

        if (Config::IsBackgroundEnabled())
        {
            log.Debug("Starting background HID/hotkey listener\n");
            AnyFSE::Logging::LogManager::Initialize("AnyFSE/Background", Config::LogLevel, Config::LogPath);
            result = Ally::Background(NULL);
        }

        return true;
    }

    bool FSE(int& result)
    {
        if (!opt::FSE() && !opt::FSENow() && !opt::FSEReboot())
        {
            return false;
        }

        result = 0;

        if (GamingExperience::IsFullscreenMode())
        {
            return true;
        }

        GamingExperience::ConfirmationMode mode = opt::FSEReboot() ? GamingExperience::Reboot
                                                : opt::FSENow() ? GamingExperience::Now
                                                                : GamingExperience::Ask;

        result = GamingExperience::EnterFSEMode( mode );
        return true;
    }

    bool Register(int &result)
    {
        if (!opt::Register() && (!opt::Empty() || Packages::IsPackageInstalled(Paths::PackageFamilyName())))
            return false;

        const std::filesystem::path library = Paths::ExePath() / Constants::AnyFseRegisterDll;
        std::wstring arguments = opt::Silent() ? Constants::RegisterSilentArguments : Constants::RegisterArgument;
        result = App::CallLibrary(library.c_str(), GetModuleHandle(NULL), NULL, arguments.data(), 0);
        return true;
    }

    bool Settings(int &result)
    {
        if (!AsSettings())
        {
            return false;
        }

        App::ShowSettings();
        result = 0;
        return true;
    }
}
