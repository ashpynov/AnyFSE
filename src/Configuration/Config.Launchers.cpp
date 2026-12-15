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

#include <filesystem>
#include "Config.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/nlohmann/json.hpp"
#include "Tools/nlohmann/adl_serializer_wstring.hpp"
#include "App/Launchers.hpp"

#ifdef ANYFSE_SETTINGS
#include <functional>
#include <tuple>
#include <utility>

template<typename Function, typename... Args>
std::function<void(std::list<LauncherConfig>&)> Detector(Function function, Args... args)
{
    return [function, arguments = std::make_tuple(std::move(args)...)]
        (std::list<LauncherConfig>& found)
    {
        std::apply(
            [&](const auto&... values)
            {
                std::invoke(function, found, values...);
            },
            arguments);
    };
}
#else
#define Detector(...) {}
#endif

namespace AnyFSE::Configuration
{
    static std::list<LauncherConfig> InitSupportedLaunchers()
    {
        std::list<LauncherConfig> result;
        {
            LauncherConfig PlayniteFullscreen = {};
            PlayniteFullscreen.Type = LauncherType::PlayniteFullscreen;
            PlayniteFullscreen.Name = L"Playnite Fullscreen";
            PlayniteFullscreen.URL = L"https://playnite.link/download/PlayniteInstaller.exe";
            PlayniteFullscreen.StartCommand = L"Playnite.FullscreenApp.exe";
            PlayniteFullscreen.StartArg = L"--hidesplashscreen";
            PlayniteFullscreen.ExStyle = WS_EX_APPWINDOW;
            PlayniteFullscreen.ProcessName = L"Playnite.FullscreenApp.exe"; // ProcessName
            PlayniteFullscreen.ExStyleAlt = WS_EX_APPWINDOW;
            PlayniteFullscreen.ProcessNameAlt = L"Playnite.DesktopApp.exe"; // ProcessNameAlt
            PlayniteFullscreen.ActivationProtocol = L"@";
            PlayniteFullscreen.OnBoot = App::Launchers::PlayniteOnBoot;
            PlayniteFullscreen.OnStarted = App::Launchers::PlayniteOnStarted;
            PlayniteFullscreen.OnRestating = App::Launchers::PlayniteSwapLauncher;
            PlayniteFullscreen.OnDetect = Detector(Config::ByInstallPath, PlayniteFullscreen.Type, L"Playnite", L"Playnite.ext");
            result.push_back(PlayniteFullscreen);
        }
        {
            LauncherConfig PlayniteDesktop = {};
            PlayniteDesktop.Type = LauncherType::PlayniteDesktop;
            PlayniteDesktop.Name = L"Playnite Desktop";
            PlayniteDesktop.URL = L"https://playnite.link/download/PlayniteInstaller.exe";
            PlayniteDesktop.StartCommand = L"Playnite.DesktopApp.exe";
            PlayniteDesktop.StartArg = L"--hidesplashscreen";
            PlayniteDesktop.ExStyle = WS_EX_APPWINDOW;
            PlayniteDesktop.ProcessName = L"Playnite.DesktopApp.exe";       // ProcessName
            PlayniteDesktop.ExStyleAlt = WS_EX_APPWINDOW;
            PlayniteDesktop.ProcessNameAlt = L"Playnite.FullscreenApp.exe"; // ProcessNameAlt
            PlayniteDesktop.ActivationProtocol = L"@";
            PlayniteDesktop.OnBoot = App::Launchers::PlayniteOnBoot;
            PlayniteDesktop.OnStarted = App::Launchers::PlayniteOnStarted;
            PlayniteDesktop.OnRestating = App::Launchers::PlayniteSwapLauncher;
            PlayniteDesktop.OnDetect = Detector(Config::ByInstallPath, PlayniteDesktop.Type, L"Playnite", L"Playnite.ext");
            result.push_back(PlayniteDesktop);
        }
        {
            LauncherConfig Heronite = {};
            Heronite.Type = LauncherType::Heronite;
            Heronite.Name = L"Heronite";
            Heronite.URL = L"https://heronite.app/";
            Heronite.StartCommand = L"heronite-rs.exe";
            Heronite.StartArg = L"--console";
            Heronite.ExStyle = WS_EX_APPWINDOW;
            Heronite.ProcessName = L"heronite-rs.exe"; // ProcessName
            Heronite.ActivationProtocol = L"@";
            Heronite.OnDetect = Detector(Config::ByInstallPath, Heronite.Type, L"Heronite", L"Heronite");
            result.push_back(Heronite);
        }
        {
            LauncherConfig SteamBigPicture = {};
            SteamBigPicture.Type = LauncherType::SteamBigPicture;
            SteamBigPicture.Name = L"Steam Big Picture";
            SteamBigPicture.URL = L"https://store.steampowered.com/about/";
            SteamBigPicture.StartCommand = L"Steam.exe";
            SteamBigPicture.StartArg = L"steam://open/bigpicture";
            SteamBigPicture.ExStyle = WS_EX_APPWINDOW;
            SteamBigPicture.NoStyle = WS_THICKFRAME;
            SteamBigPicture.ProcessName = L"steamwebhelper.exe";
            SteamBigPicture.ClassName = L"SDL_app";
            SteamBigPicture.IsTrayAggressive = true;
            SteamBigPicture.OnRestating = App::Launchers::SteamSwapLauncher;
            SteamBigPicture.OnDetect = Detector(Config::FindSteam);
            result.push_back(SteamBigPicture);
        }
        {
            LauncherConfig Steam = {};
            Steam.Type = LauncherType::Steam;
            Steam.Name = L"Steam Desktop";
            Steam.URL = L"https://store.steampowered.com/about/";
            Steam.StartCommand = L"Steam.exe";
            Steam.StartArg = L"";
            Steam.ExStyle = WS_EX_APPWINDOW;
            Steam.ProcessName = L"steamwebhelper.exe";
            Steam.ClassName = L"SDL_app";
            Steam.IsTrayAggressive = true;
            Steam.OnRestating = App::Launchers::SteamSwapLauncher;
            result.push_back(Steam);
        }
        {
            LauncherConfig BigBox = {};
            BigBox.Type = LauncherType::BigBox;
            BigBox.Name = L"BigBox";
            BigBox.URL = L"https://www.launchbox-app.com/download";
            BigBox.StartCommand = L"BigBox.exe";
            BigBox.ExStyle = WS_EX_APPWINDOW;
            BigBox.ProcessName = L"BigBox.exe";
            BigBox.OnDetect = Detector(Config::FindBigBox);
            result.push_back(BigBox);
        }
        {
            LauncherConfig OneGameLauncher = {};
            OneGameLauncher.Type = LauncherType::OneGameLauncher;
            OneGameLauncher.Name = L"One Game Launcher";
            OneGameLauncher.URL = L"https://ogl.app/";
            OneGameLauncher.StartCommand = L"ogl://";
            OneGameLauncher.NoStyle = WS_VISIBLE;
            OneGameLauncher.ProcessName = L"OneGameLauncher.exe";
            OneGameLauncher.ClassName = L"Windows.UI.Core.CoreWindow";
            OneGameLauncher.ActivationProtocol = L"@";
            OneGameLauncher.AppUserModelID = L"62269AlexShats.OneGameLauncher_gghb1w55myjr2!App";
            OneGameLauncher.OnDetect = Detector(Config::ByAppUserModelID, OneGameLauncher.Type, OneGameLauncher.AppUserModelID);
            result.push_back(OneGameLauncher);
        }
        {
            LauncherConfig Shift = {};
            Shift.Type = LauncherType::ShiftGameLauncher;
            Shift.Name = L"Shift Game Launcher";
            Shift.URL = L"https://apps.microsoft.com/detail/9PJW4XLWDJLR";
            Shift.StartCommand = L"shiftlauncher://";
            Shift.ProcessName = L"shiftlauncher.exe";
            Shift.ClassName = L"ShiftLauncher";
            Shift.ActivationProtocol = L"@";
            Shift.AppUserModelID = L"HealthyBread.ShiftLauncher_w2r0zaqdfadz2!ShiftLauncher";
            Shift.OnDetect = Detector(Config::ByAppUserModelID, Shift.Type, Shift.AppUserModelID);
            result.push_back(Shift);
        }
        {
            LauncherConfig PocketDeck = {};
            PocketDeck.Type = LauncherType::PocketDeck;
            PocketDeck.Name = L"PocketDeck";
            PocketDeck.URL = L"https://www.pocketdeckapp.com/";
            PocketDeck.StartCommand = L"PocketDeck.exe";
            PocketDeck.ProcessName = L"PocketDeck.exe";
            PocketDeck.OnDetect = Detector(Config::FindPocketDeck);
            result.push_back(PocketDeck);
        }
        {
            LauncherConfig RetroBat = {};
            RetroBat.Type = LauncherType::RetroBat;
            RetroBat.Name = L"RetroBat";
            RetroBat.URL = L"https://www.retrobat.org/download/";
            RetroBat.StartCommand = L"RetroBat.exe";
            RetroBat.ProcessName = L"emulationstation.exe";
            RetroBat.ClassName = L"SDL_app";
            RetroBat.ProcessNameAlt = L"retrobat.exe";

            RetroBat.OnStarted = App::Launchers::FocusLauncher;
            RetroBat.OnDetect = Detector(Config::FindRetroBat);

            result.push_back(RetroBat);
        }
        {
            LauncherConfig ArmouryCrate = {};
            ArmouryCrate.Type = LauncherType::ArmouryCrate;
            ArmouryCrate.Name = L"Armoury Crate SE";
            ArmouryCrate.URL = L"https://armoury-crate.com/#download";
            ArmouryCrate.StartCommand = L"asusac://";
            ArmouryCrate.NoStyle = WS_VISIBLE;
            ArmouryCrate.ProcessName = L"ArmouryCrateSe.exe";
            ArmouryCrate.ClassName = L"Windows.UI.Core.CoreWindow";
            ArmouryCrate.ActivationProtocol = L"@";
            ArmouryCrate.AppUserModelID = L"B9ECED6F.ArmouryCrateSE_qmba6cd70vzyy!App";
            result.push_back(ArmouryCrate);
        }
        {
            LauncherConfig Kodi = {};
            Kodi.Type = LauncherType::Kodi;
            Kodi.Name = L"Kodi";
            Kodi.URL = L"https://kodi.tv/download/windows/";
            Kodi.StartCommand = L"kodi.exe";
            Kodi.ProcessName = L"kodi.exe";
            Kodi.ClassName = L"Kodi";
            Kodi.OnDetect = Detector(Config::ByInstallPath, Kodi.Type, L"Kodi", L"");
            result.push_back(Kodi);
        }
        {
            LauncherConfig Cortex = {};
            Cortex.Type = LauncherType::Cortex;
            Cortex.Name = L"Razer Cortex";
            Cortex.URL = L"https://www.razer.com/cortex";
            Cortex.StartCommand = L"RazerCortex.Shell.exe";
            Cortex.ProcessName = L"RazerCortex.Shell.exe";
            Cortex.ClassName = L"RazerCortexMainWnd";
            Cortex.OnDetect = Detector(Config::ByInstallPath, Cortex.Type, L"Razer Cortex", L"");
            result.push_back(Cortex);
        }
        {
            LauncherConfig GeForceNow = {};
            GeForceNow.Type = LauncherType::GeForceNow;
            GeForceNow.Name = L"NVIDIA GeForce NOW";
            GeForceNow.URL = L"https://www.nvidia.com/en-us/geforce-now/download/";
            GeForceNow.StartCommand = L"GeForceNOW.exe";
            GeForceNow.ProcessName = L"GeForceNOW.exe";
            GeForceNow.ClassName = L"CEFCLIENT";
            GeForceNow.OnDetect = Detector(Config::ByInstallPath, GeForceNow.Type, L"GeForceNOW", L"GeForceNOW");
            GeForceNow.OnStarted = App::Launchers::GeForceBorderless;
            GeForceNow.XboxModeChanged = App::Launchers::GeForceBorderless;
            result.push_back(GeForceNow);
        }
        // {
        //     LauncherConfig Xbox = {};
        //     Xbox.Type = LauncherType::Native;
        //     Xbox.Name = L"Xbox";
        //     Xbox.AppUserModelID = L"Microsoft.GamingApp_8wekyb3d8bbwe!Microsoft.Xbox.App";
        //     Xbox.StartCommand = Xbox.AppUserModelID;
        //     result.push_back(Xbox);
        // }
        return result;
    }

    std::list<LauncherConfig> Config::LauncherConfigs = InitSupportedLaunchers();

    LauncherType Config::GetConfiguredLauncher(const std::wstring& startCommand, const std::wstring& startArg)
    {
        if (startCommand.empty())
            return LauncherType::None;

        const auto command = Unicode::to_lower(startCommand);
        const auto filename = Unicode::to_lower(std::filesystem::path(startCommand).filename());
        const auto arguments = Unicode::to_lower(startArg);
        LauncherType fallback = LauncherType::Custom;

        for (const auto& launcher : LauncherConfigs)
        {
            const auto presetCommand = Unicode::to_lower(launcher.StartCommand);
            if (presetCommand != command && (filename.empty() || presetCommand != filename))
                continue;

            // Keep the existing preset when arguments are missing or customized.
            if (fallback == LauncherType::Custom)
                fallback = launcher.Type;
            if (Unicode::to_lower(launcher.StartArg) == arguments)
                return launcher.Type;
        }
        return fallback;
    }

    LauncherConfig Config::GetLauncherDefaults(LauncherType type, const std::wstring& path)
    {
        LauncherConfig launcher;
        GetLauncherDefaults(type, path, launcher);
        return launcher;
    }

    bool Config::GetLauncherDefaults(LauncherType type, const std::wstring& path, LauncherConfig& out)
    {
        out = LauncherConfig();
        out.Type = type;
        if (type == LauncherType::None)
        {
            out.Name = L"None";
            return true;
        }

        bool recognized = false;
        for (const auto& launcher : LauncherConfigs)
        {
            if (launcher.Type == type && (type != LauncherType::Native
                || Unicode::to_lower(launcher.StartCommand) == Unicode::to_lower(path)))
            {
                out = launcher;
                recognized = true;
                break;
            }
        }

        if (type == LauncherType::Custom)
        {
            out.StartCommand = path;
            out.IsCustom = true;
            out.Name = GetApplicationName(path);
            out.ProcessName = std::filesystem::path(path).filename();
        }

        // Only file-based presets use an installation directory. Custom commands and native IDs are already complete.
        if (!path.empty() && recognized && type != LauncherType::Native
            && out.StartCommand.find(L"://") == std::wstring::npos)
            out.StartCommand = (std::filesystem::path(path) / out.StartCommand);
        if (out.IconFile.empty())
            out.IconFile = out.AppUserModelID.empty() ? out.StartCommand : L"@" + out.AppUserModelID;
        return recognized;
    }

    bool Config::LoadLauncherSettings()
    {
        bLauncherLoaded = false;
        const json config = GetConfig();
        const std::wstring launcher = config.value(json::json_pointer("/Launcher/Path"), std::wstring());
        CustomSettings = config.value(json::json_pointer("/Launcher/CustomSettings"), Launcher.IsCustom);
        bLauncherLoaded = LoadLauncherSettings(config, launcher, Launcher);
        return bLauncherLoaded;
    }

    bool Config::LoadLauncherSettings(const json& config, const std::wstring &path, LauncherConfig& out, std::optional<LauncherType> type)
    {
        const bool sameLauncher = path == config.value(json::json_pointer("/Launcher/StartCommand"), path);
        const auto arguments = sameLauncher ? config.value(json::json_pointer("/Launcher/StartArg"), std::wstring()) : std::wstring();
        const auto configuredType = GetConfiguredLauncher(path, arguments);
        const auto launcherType = type.value_or(configuredType);
        const auto defaultsPath = launcherType == LauncherType::Custom || launcherType == LauncherType::Native
            ? path : std::filesystem::path(path).parent_path().native();
        GetLauncherDefaults(launcherType, defaultsPath, out);

        if (sameLauncher && out.Type == configuredType)
            out.Name = config.value(json::json_pointer("/Launcher/Name"), out.Name);

        if ((out.Type == Custom || config.value(json::json_pointer("/Launcher/CustomSettings"), out.IsCustom))
            && sameLauncher && out.Type == configuredType)
        {
            out.StartCommand    = config.value(json::json_pointer("/Launcher/StartCommand"),   out.StartCommand);
            out.StartArg        = config.value(json::json_pointer("/Launcher/StartArg"),       out.StartArg);
            //out.ExStyle         = config.value(json::json_pointer("/Launcher/ExStyle"),        out.ExStyle);
            //out.NoStyle         = config.value(json::json_pointer("/Launcher/NoStyle"),        out.NoStyle);
            out.ProcessName     = config.value(json::json_pointer("/Launcher/ProcessName"),    out.ProcessName);
            out.ClassName       = config.value(json::json_pointer("/Launcher/ClassName"),      out.ClassName);
            out.WindowTitle     = config.value(json::json_pointer("/Launcher/WindowTitle"),    out.WindowTitle);
            //out.ExStyleAlt      = config.value(json::json_pointer("/Launcher/ExStyleAlt"),     out.ExStyleAlt);
            //out.NoStyleAlt      = config.value(json::json_pointer("/Launcher/NoStyleAlt"),     out.NoStyleAlt);
            out.ProcessNameAlt  = config.value(json::json_pointer("/Launcher/ProcessNameAlt"), out.ProcessNameAlt);
            out.ClassNameAlt    = config.value(json::json_pointer("/Launcher/ClassNameAlt"),   out.ClassNameAlt);
            out.WindowTitleAlt  = config.value(json::json_pointer("/Launcher/WindowTitleAlt"), out.WindowTitleAlt);
            out.IconFile        = config.value(json::json_pointer("/Launcher/IconFile"),       out.IconFile);
        }
        return true;
    }

    bool Config::LoadLauncherSettings(const std::wstring& path, LauncherConfig& out, std::optional<LauncherType> type)
    {
        return LoadLauncherSettings(GetConfig(), path, out, type);
    }

}
