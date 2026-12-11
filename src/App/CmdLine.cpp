#include <filesystem>
#include <string>

#include "Tools/Registry.hpp"
#include "Tools/Process.hpp"
#include "Tools/Paths.hpp"
#include "Tools/HomeApp.hpp"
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

    static bool AsBackground(LPSTR lpCmdLine)
    {
        return _stricmp(lpCmdLine, "/Background") == 0;
    }

    bool AsFSE(LPSTR lpCmdLine)
    {
        for (char *a = lpCmdLine; *a; a++)
        {
            if (_strnicmp(a, "/FSE", 4) == 0)
            {
                return true;
            }
        }
        return false;
    }

    bool AsFSENow(LPSTR lpCmdLine)
    {
        for (char *a = lpCmdLine; *a; a++)
        {
            if (_strnicmp(a, "/FSENow", 7) == 0)
            {
                return true;
            }
        }
        return false;
    }

    bool AsFSEReboot(LPSTR lpCmdLine)
    {
        for (char *a = lpCmdLine; *a; a++)
        {
            if (_strnicmp(a, "/FSEReboot", 10) == 0)
            {
                return true;
            }
        }
        return false;
    }

    bool AsSilentRegister(LPSTR lpCmdLine)
    {
        bool hasRegister = false;
        bool hasSilent = false;
        for (char *a = lpCmdLine; *a; a++)
        {
            if (!hasRegister && _strnicmp(a, Constants::RegisterArgumentA, sizeof(Constants::RegisterArgumentA) - 1) == 0)
                hasRegister = true;
            if (!hasSilent && _strnicmp(a, Constants::SilentArgumentA, sizeof(Constants::SilentArgumentA) - 1) == 0)
                hasSilent = true;

            if (hasRegister && hasSilent)
                return true;
        }
        return false;
    }

    bool AsSettings(LPSTR lpCmdLine)
    {
        // no gamingapp:/// protocol specified
        if (strlen(lpCmdLine) == 0)
        {
            return true;
        }
        // Settings or Config is not exists
        //
        if (!Config::IsConfigured())
        {
            return true;
        }

        for (char *a = lpCmdLine; *a; a++)
        {
            if (_strnicmp(a, "/Settings", 9) == 0)
            {
                return true;
            }
        }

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

    bool Launcher(LPSTR lpCmdLine, int &result)
    {
        if (_stricmp(lpCmdLine, Constants::LauncherArgumentA) != 0)
            return false;
        Launchers::StartLauncher(false);
        result = 0;
        return true;
    }

    bool AdminApps(LPSTR lpCmdLine, int &result)
    {
        if (_stricmp(lpCmdLine, Constants::AdminAppsArgumentA) != 0)
            return false;
        Launchers::LaunchStartupApps(true);
        result = 0;
        return true;
    }

    bool Background(LPSTR lpCmdLine, int& result)
    {
        if (!AsBackground(lpCmdLine))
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

    bool FSE(LPSTR lpCmdLine, int& result)
    {
        if (!AsFSE(lpCmdLine))
        {
            return false;
        }

        result = 0;

        if (GamingExperience::IsFullscreenMode())
        {
            return true;
        }

        GamingExperience::ConfirmationMode mode = AsFSEReboot(lpCmdLine) ? GamingExperience::Reboot
                                                : AsFSENow(lpCmdLine)    ? GamingExperience::Now
                                                                         : GamingExperience::Ask;

        result = GamingExperience::EnterFSEMode( mode );
        return true;
    }

    bool RegisterSilent(LPSTR lpCmdLine, int &result)
    {
        if (!AsSilentRegister(lpCmdLine))
            return false;

        const std::filesystem::path library = Paths::ExePath() / Constants::AnyFseSettingsDll;
        std::string arguments = Constants::RegisterSilentArgumentsA;
        result = App::CallLibrary(library.c_str(), GetModuleHandle(NULL), NULL, arguments.data(), 0);
        return true;
    }

    bool Settings(LPSTR lpCmdLine, int &result)
    {
        if (!AsSettings(lpCmdLine))
        {
            return false;
        }

        App::ShowSettings();
        result = 0;
        return true;
    }
}
