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
#include <fstream>
#include <sstream>
#include "Config.hpp"
#include "App/Constants.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Paths.hpp"
#include "Tools/nlohmann/json.hpp"
#include "Tools/nlohmann/adl_serializer_wstring.hpp"

#pragma comment(lib, "version.lib")

namespace c = AnyFSE::App::Constants;

namespace AnyFSE::Configuration
{
    namespace fs = std::filesystem;
    using jp = json::json_pointer;

    void to_json(json& value, const StartupApp& app)
    {
        value = json{ {"Path", app.Path}, {"Args", app.Args}, {"Enabled", app.Enabled}, {"AsAdmin", app.AsAdmin} };
    }

    void from_json(const json& value, StartupApp& app)
    {
        value.at("Path").get_to(app.Path);
        value.at("Args").get_to(app.Args);
        value.at("Enabled").get_to(app.Enabled);
        app.AsAdmin = value.value("AsAdmin", false);
    }

    LogLevels       Config::LogLevel = LogLevels::Disabled;
    std::wstring    Config::LogPath = L"";
    bool            Config::CustomSettings;
    LauncherConfig  Config::Launcher;
    bool            Config::AggressiveMode = false;
    bool            Config::FseOnStartup = false;
    bool            Config::SplashShowAnimation = true;
    bool            Config::SplashShowLogo = true;
    bool            Config::SplashLargeLogo = false;
    bool            Config::SplashShowText = true;
    std::wstring    Config::SplashCustomText = L"";
    bool            Config::SplashShowVideo = true;
    bool            Config::SplashTillEnd = false;
    std::wstring    Config::SplashVideoPath = L"";
    bool            Config::SplashVideoMute = false;
    bool            Config::SplashVideoLoop = false;
    bool            Config::SplashVideoPause = true;
    bool            Config::SplashSimplifiedSwitch = true;
    bool            Config::SplashSimplifiedSwitchText = true;
    bool            Config::QuickStart = false;
    bool            Config::AsAdmin = false;
    bool            Config::CleanupFailedStart = true;
    DWORD           Config::RestartDelay = 1000;
    std::list<StartupApp> Config::StartupApps;
    bool            Config::ExitFSEOnHomeExit = false;
    bool            Config::HotkeysEnable = false;

    int             Config::UpdateCheckInterval = -2;
    std::wstring    Config::UpdateLastCheck;
    std::wstring    Config::UpdateLastVersion;
    bool            Config::UpdatePreRelease = false;
    bool            Config::UpdateNotifications = true;
    std::wstring    Config::Locale = L"";

    bool            Config::AllyHidEnable = false;
    int             Config::AllyHidModeMouse = Config::MouseDisabled;
    bool            Config::AllyControlModeHotkeys = false;
    bool            Config::AllyControlModeHaptic = true;
    bool            Config::AllyHidExtraCommandsEnable = false;
    std::wstring    Config::AllyHidACPress = L"GamebarCommandCenter";
    std::wstring    Config::AllyHidACHold = L"TaskSwitcher";
    std::wstring    Config::AllyHidCCPress = L"HomeApp";
    std::wstring    Config::AllyHidLibraryPress = L"HomeApp";
    std::wstring    Config::AllyHidModeACPress = L"";
    std::wstring    Config::AllyHidModeACHold = L"";
    std::wstring    Config::AllyHidModeCCPress = L"";
    std::wstring    Config::AllyHidModeLibraryPress = L"";

    bool Config::IsConfigured()
    {
        return fs::exists(GetConfigFileA());
    }

    std::string Config::GetConfigFileA(bool readOnly)
    {
        return Unicode::to_string((fs::path(Paths::GetConfigPath()) / c::AnyFseConfigFile).wstring());
    }

    json Config::GetConfig()
    {
        json config = json::parse("{}");
        if (fs::exists(GetConfigFileA()))
        {
            try
            {
                std::ifstream j(GetConfigFileA());
                config = json::parse(j);
            }
            catch(...) {}
        }
        return config;
    }

    bool Config::IsHidListenerEnabled()
    {
        return HotkeysEnable || AllyHidEnable;
    }

    void Config::LoadExitFSEOnHomeExit()
    {
        json config = GetConfig();
        ExitFSEOnHomeExit       = config.value(jp("/Extra/ExitFSEOnHomeExit"), false);
    }

    void Config::Load()
    {
        LogPath = Tools::Paths::GetLogsPath();

        json config = GetConfig();

        FseOnStartup = true;

        LogLevel                = (LogLevels)config.value(jp("/Log/Level"),  (int)LogLevels::Disabled);
        AggressiveMode          = config.value(jp("/AggressiveMode"),        false);
        QuickStart              = config.value(jp("/QuickStart"),            false);
        AsAdmin                 = config.value(jp("/as_admin"),              false);
        CleanupFailedStart      = config.value(jp("/CleanupFailedStart"),    true);
        RestartDelay            = config.value(jp("/RestartDelay"),          (DWORD)1000);

        SplashShowAnimation     = config.value(jp("/Splash/ShowAnimation"),  true);
        SplashShowLogo          = config.value(jp("/Splash/ShowLogo"),       true);
        SplashLargeLogo         = config.value(jp("/Splash/LargeLogo"),      false);
        SplashShowText          = config.value(jp("/Splash/ShowText"),       true);
        SplashCustomText        = config.value(jp("/Splash/CustomText"),     std::wstring());

        SplashShowVideo         = config.value(jp("/Splash/ShowVideo"),      true);
        SplashTillEnd           = config.value(jp("/Splash/TillEnd"),        false);
        SplashVideoPath         = config.value(jp("/Splash/Video/Path"),     std::wstring());
        SplashVideoMute         = config.value(jp("/Splash/Video/Mute"),     false);
        SplashVideoLoop         = config.value(jp("/Splash/Video/Loop"),     false);
        SplashVideoPause        = config.value(jp("/Splash/Video/Pause"),    true);
        SplashSimplifiedSwitch  = config.value(jp("/Splash/SimplifiedSwitch"), true);
        SplashSimplifiedSwitchText = config.value(jp("/Splash/SimplifiedSwitchText"), true);
        StartupApps             = config.value(jp("/StartupApps"),           std::list<StartupApp>());
        ExitFSEOnHomeExit       = config.value(jp("/Extra/ExitFSEOnHomeExit"), false);
        HotkeysEnable           = config.value(jp("/Hotkeys/Enable"),       false);

        UpdatePreRelease        = config.value(jp("/Update/PreRelease"),     false);
        UpdateNotifications     = config.value(jp("/Update/Notifications"),  true);
        UpdateLastVersion       = config.value(jp("/Update/LastVersion"),    std::wstring());
        UpdateLastCheck         = config.value(jp("/Update/LastCheck"),      std::wstring());
        UpdateCheckInterval     = config.value(jp("/Update/CheckInterval"),  -2);
        Locale                  = config.value(jp("/Locale"),                std::wstring(L""));

        AllyHidEnable           = config.value(jp("/AllyHid/Enable"),       false);
        AllyHidModeMouse        = config.value(jp("/AllyHid/ModeMouse"), int(MouseDisabled));
        AllyControlModeHotkeys  = config.value(jp("/Ally/ControlModeHotkeys"), false);
        AllyControlModeHaptic   = config.value(jp("/Ally/ControlModeHaptic"), true);
        AllyHidACPress          = config.value(jp("/AllyHid/ACPress"),      std::wstring(L"GamebarCommandCenter"));
        AllyHidACHold           = config.value(jp("/AllyHid/ACHold"),       std::wstring(L"TaskSwitcher"));
        AllyHidCCPress          = config.value(jp("/AllyHid/CCPress"),      std::wstring(L"HomeApp"));
        AllyHidLibraryPress     = config.value(jp("/AllyHid/LibraryPress"), std::wstring(L"HomeApp"));
        AllyHidModeACPress      = config.value(jp("/AllyHid/ModeACPress"),  std::wstring(L"ArmouryCrate"));
        AllyHidModeACHold       = config.value(jp("/AllyHid/ModeACHold"),   std::wstring(L"AnyFSESettings"));
        AllyHidModeCCPress      = config.value(jp("/AllyHid/ModeCCPress"),  std::wstring(L""));
        AllyHidModeLibraryPress = config.value(jp("/AllyHid/ModeLibraryPress"), std::wstring(L""));

        std::wstring launcher   = config.value(jp("/Launcher/Path"),         std::wstring());


        LoadLauncherSettings(config, launcher, Launcher);
        CustomSettings = config.value(jp("/Launcher/CustomSettings"), Launcher.IsCustom);
    }

    bool Config::LoadLauncherSettings(const json& config, const std::wstring &path, LauncherConfig& out, std::optional<LauncherType> type)
    {
        const bool sameLauncher = path == config.value(jp("/Launcher/StartCommand"), path);
        const auto arguments = sameLauncher ? config.value(jp("/Launcher/StartArg"), std::wstring()) : std::wstring();
        const auto configuredType = GetConfiguredLauncher(path, arguments);
        const auto launcherType = type.value_or(configuredType);
        const auto defaultsPath = launcherType == LauncherType::Custom || launcherType == LauncherType::Native
            ? path : fs::path(path).parent_path().wstring();
        GetLauncherDefaults(launcherType, defaultsPath, out);

        if (sameLauncher && out.Type == configuredType)
            out.Name = config.value(jp("/Launcher/Name"), out.Name);

        if ((out.Type == Custom || config.value(jp("/Launcher/CustomSettings"), out.IsCustom))
            && sameLauncher && out.Type == configuredType)
        {
            out.StartCommand    = config.value(jp("/Launcher/StartCommand"),   out.StartCommand);
            out.StartArg        = config.value(jp("/Launcher/StartArg"),       out.StartArg);
            //out.ExStyle         = config.value(jp("/Launcher/ExStyle"),        out.ExStyle);
            //out.NoStyle         = config.value(jp("/Launcher/NoStyle"),        out.NoStyle);
            out.ProcessName     = config.value(jp("/Launcher/ProcessName"),    out.ProcessName);
            out.ClassName       = config.value(jp("/Launcher/ClassName"),      out.ClassName);
            out.WindowTitle     = config.value(jp("/Launcher/WindowTitle"),    out.WindowTitle);
            //out.ExStyleAlt      = config.value(jp("/Launcher/ExStyleAlt"),     out.ExStyleAlt);
            //out.NoStyleAlt      = config.value(jp("/Launcher/NoStyleAlt"),     out.NoStyleAlt);
            out.ProcessNameAlt  = config.value(jp("/Launcher/ProcessNameAlt"), out.ProcessNameAlt);
            out.ClassNameAlt    = config.value(jp("/Launcher/ClassNameAlt"),   out.ClassNameAlt);
            out.WindowTitleAlt  = config.value(jp("/Launcher/WindowTitleAlt"), out.WindowTitleAlt);
            out.IconFile        = config.value(jp("/Launcher/IconFile"),       out.IconFile);
        }
        return true;
    }

    bool Config::LoadLauncherSettings(const std::wstring& path, LauncherConfig& out, std::optional<LauncherType> type)
    {
        return LoadLauncherSettings(GetConfig(), path, out, type);
    }

    void Config::Save()
    {
        fs::create_directories(Paths::GetConfigPath());
        json config = GetConfig();

        config["Launcher"]["Path"]              = Launcher.StartCommand;
        config["Launcher"]["Name"]              = Launcher.Name;
        config["Launcher"]["CustomSettings"]    = CustomSettings;
        config["Launcher"]["StartCommand"]      = Launcher.StartCommand;
        config["Launcher"]["StartArg"]          = Launcher.StartArg;
        //config["Launcher"]["ExStyle"]         = Launcher.ExStyle;
        //config["Launcher"]["NoStyle"]         = Launcher.NoStyle;
        config["Launcher"]["ProcessName"]       = Launcher.ProcessName;
        config["Launcher"]["ClassName"]         = Launcher.ClassName;
        config["Launcher"]["WindowTitle"]       = Launcher.WindowTitle;
        //config["Launcher"]["ExStyleAlt"]        = Launcher.ExStyleAlt;
        //config["Launcher"]["NoStyleAlt"]        = Launcher.NoStyleAlt;
        config["Launcher"]["ProcessNameAlt"]    = Launcher.ProcessNameAlt;
        config["Launcher"]["ClassNameAlt"]      = Launcher.ClassNameAlt;
        config["Launcher"]["WindowTitleAlt"]    = Launcher.WindowTitleAlt;
        config["Launcher"]["IconFile"]          = Launcher.IconFile;

        config["Splash"]["ShowAnimation"]       = SplashShowAnimation;
        config["Splash"]["ShowLogo"]            = SplashShowLogo;
        config["Splash"]["LargeLogo"]           = SplashLargeLogo;
        config["Splash"]["ShowText"]            = SplashShowText;
        config["Splash"]["ShowVideo"]           = SplashShowVideo;
        config["Splash"]["TillEnd"]             = SplashTillEnd;
        config["Splash"]["SimplifiedSwitch"]    = SplashSimplifiedSwitch;
        config["Splash"]["SimplifiedSwitchText"] = SplashSimplifiedSwitchText;

        config["Splash"]["CustomText"]          = SplashCustomText;

        config["Splash"]["Video"]["Path"]       = SplashVideoPath;
        config["Splash"]["Video"]["Mute"]       = SplashVideoMute;
        config["Splash"]["Video"]["Loop"]       = SplashVideoLoop;
        config["Splash"]["Video"]["Pause"]      = SplashVideoPause;

        config["Log"]["Level"]                  = (int)LogLevel;

        config["QuickStart"]                    = QuickStart;
        config["as_admin"]                      = AsAdmin;
        config["CleanupFailedStart"]            = CleanupFailedStart;
        config["RestartDelay"]                  = RestartDelay;

        config["AggressiveMode"]                = AggressiveMode;
        config["StartupApps"]                   = StartupApps;

        config["Extra"]["ExitFSEOnHomeExit"]    = ExitFSEOnHomeExit;

        config["Hotkeys"]["Enable"]             = HotkeysEnable;

        config["Update"]["PreRelease"]          = UpdatePreRelease;
        config["Update"]["Notifications"]       = UpdateNotifications;
        config["Update"]["LastVersion"]         = UpdateLastVersion;
        config["Update"]["LastCheck"]           = UpdateLastCheck;
        config["Update"]["CheckInterval"]       = UpdateCheckInterval;
        config["Locale"]                        = Locale;

        config["AllyHid"]["Enable"]             = AllyHidEnable;
        config["AllyHid"]["ModeMouse"]          = AllyHidModeMouse;
        config["Ally"]["ControlModeHotkeys"]    = AllyControlModeHotkeys;
        config["Ally"]["ControlModeHaptic"]     = AllyControlModeHaptic;
        config["AllyHid"]["ACPress"]            = AllyHidACPress;
        config["AllyHid"]["ACHold"]             = AllyHidACHold;
        config["AllyHid"]["CCPress"]            = AllyHidCCPress;
        config["AllyHid"]["LibraryPress"]       = AllyHidLibraryPress;
        config["AllyHid"]["ModeACPress"]        = AllyHidModeACPress;
        config["AllyHid"]["ModeACHold"]         = AllyHidModeACHold;
        config["AllyHid"]["ModeCCPress"]        = AllyHidModeCCPress;
        config["AllyHid"]["ModeLibraryPress"]   = AllyHidModeLibraryPress;

        std::ofstream file(GetConfigFileA(false));
        file << config.dump(4);
        file.close();
    }

    void Config::SaveWindowPlacement(int cmdShow, const RECT &rcNormalPosition)
    {
        json config = GetConfig();
        config["WindowPos"]["Left"] = rcNormalPosition.left;
        config["WindowPos"]["Top"] = rcNormalPosition.top;
        config["WindowPos"]["Right"] = rcNormalPosition.right;
        config["WindowPos"]["Bottom"] = rcNormalPosition.bottom;
        config["WindowPos"]["State"] = cmdShow;

        std::ofstream file(GetConfigFileA(false));
        file << config.dump(4);
        file.close();
    }

    int Config::LoadWindowPlacement(RECT *prcNormalPosition)
    {
        json config = GetConfig();

        prcNormalPosition->left = config.value(jp("/WindowPos/Left"), 0);
        prcNormalPosition->top = config.value(jp("/WindowPos/Top"), 0);
        prcNormalPosition->right = config.value(jp("/WindowPos/Right"), 0);
        prcNormalPosition->bottom = config.value(jp("/WindowPos/Bottom"), 0);

        return config.value(jp("/WindowPos/State"), 0);
    }

    void Config::SaveUpdateVersion(const std::wstring & lastVersion)
    {
        SYSTEMTIME st;
        GetLocalTime(&st);

        wchar_t currentTime[64];
        swprintf_s(currentTime, L"%04d-%02d-%02dT%02d:%02d:%02d",
                st.wYear, st.wMonth, st.wDay,
                st.wHour, st.wMinute, st.wSecond);

        Config::UpdateLastVersion = lastVersion;
        Config::UpdateLastCheck = currentTime;

        json config = GetConfig();

        config["Update"]["LastVersion"] = Config::UpdateLastVersion;
        config["Update"]["LastCheck"] = Config::UpdateLastCheck;

        std::ofstream file(GetConfigFileA(false));
        file << config.dump(4);
        file.close();
    }

    std::wstring Config::GetApplicationName(const std::wstring &filePath)
    {
        std::wstring name = GetFileDescription(filePath);

        if (name.empty())
        {
            namespace fs = std::filesystem;
            fs::path p(filePath);
            name = p.filename().replace_extension(L"").wstring();
        }
        return name;
    }

    std::wstring Config::GetFileDescription(const std::wstring &filePath)
    {
        DWORD dummy;
        DWORD size = GetFileVersionInfoSize(filePath.c_str(), &dummy);
        if (size == 0)
        {
            return L"";
        }

        std::vector<BYTE> data(size);
        if (!GetFileVersionInfo(filePath.c_str(), 0, size, data.data()))
        {
            return L"";
        }

        // Get the file description
        struct LANGANDCODEPAGE
        {
            WORD language;
            WORD codePage;
        } *lpTranslate;

        UINT cbTranslate;
        if (!VerQueryValue(data.data(), TEXT("\\VarFileInfo\\Translation"),
                           (LPVOID *)&lpTranslate, &cbTranslate))
        {
            return L"";
        }

        // Try each language and code page
        for (UINT i = 0; i < (cbTranslate / sizeof(LANGANDCODEPAGE)); i++)
        {
            wchar_t subBlock[256];
            swprintf(subBlock, 256,
                     L"\\StringFileInfo\\%04x%04x\\FileDescription",
                     lpTranslate[i].language, lpTranslate[i].codePage);

            wchar_t *buffer = nullptr;
            UINT dwBytes;
            if (VerQueryValue(data.data(), subBlock, (LPVOID *)&buffer, &dwBytes))
            {
                return std::wstring(buffer);
            }
        }

        return L"";
    }
}
