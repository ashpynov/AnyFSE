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

#pragma once

#include <string>
#include <windows.h>
#include <list>
#include <map>
#include <optional>
#include "Logging/Logger.hpp"
#include "Tools/nlohmann/json_fwd.hpp"
#include "Tools/Event.hpp"

using json = nlohmann::json;

namespace AnyFSE::Configuration
{
    enum LauncherType
    {
        Unknown = -1,
        None = 0,
        Custom,
        Native,
        PlayniteFullscreen,
        PlayniteDesktop,
        ArmouryCrate,
        SteamBigPicture,
        Steam,
        BigBox,
        OneGameLauncher,
        RetroBat,
        Kodi,
        Cortex,
        PocketDeck,
        ShiftGameLauncher,
        Heronite,
        GeForceNow
    };

    struct LauncherConfig
    {
        LauncherType Type = LauncherType::None;
        std::wstring Name;
        std::wstring URL;
        std::wstring StartCommand;
        std::wstring StartArg;

        DWORD ExStyle = 0;
        DWORD NoStyle = 0;
        std::wstring ProcessName;
        std::wstring ClassName;
        std::wstring WindowTitle;

        DWORD ExStyleAlt = 0;
        DWORD NoStyleAlt = 0;
        std::wstring ProcessNameAlt;
        std::wstring ClassNameAlt;
        std::wstring WindowTitleAlt;
        std::wstring IconFile;
        bool IsTrayAggressive = false;
        std::wstring ActivationProtocol;
        bool IsCustom = false;
        bool IsPortable = false;
        std::wstring AppUserModelID;

        std::function<void(std::list<LauncherConfig>& found)> OnDetect;

        Event OnBoot;
        Event OnStarted;
        Event OnRestating;
        Event XboxModeChanged;
    };

    struct StartupApp
    {
        std::wstring Path;
        std::wstring Args;
        bool Enabled = false;
        bool AsAdmin = false;
    };

    class Config
    {
            static json Parse(const std::string& content);
            static std::list<LauncherConfig> LauncherConfigs;

            Config() {};

            // Unsafe
        public:
            static void GetStartupConfigured();
            static bool IsFseOnStartupConfigured();
            static bool IsNativeConfigured();
            static bool IsAnyFSEConfigured();
            static bool FindInstalledLaunchers(std::list<LauncherConfig> &found);
            static bool FindNotInstalledLaunchers(std::list<LauncherConfig> &found);
            static bool AddLauncher(std::list<LauncherConfig>& found, LauncherType type, const std::wstring& installPath,
                const std::wstring& launcherName = L"");
            static std::wstring GetNativePath(const std::wstring &launcher);
            static void ByInstallPath(std::list<LauncherConfig>& found, LauncherType type, std::wstring installPath, std::wstring associationPath = L"");
            static void ByAppUserModelID(std::list<LauncherConfig> &found, LauncherType type, std::wstring appUserModelID);

            static void FindSteam(std::list<LauncherConfig>& found);
            static void FindBigBox(std::list<LauncherConfig>& found);
            static void FindNativeLaunchers(std::list<LauncherConfig> &found);
            static void FindArmouryCrate(std::list<LauncherConfig> &found);
            static void FindRetroBat(std::list<LauncherConfig>& found);
            static void FindPocketDeck(std::list<LauncherConfig>& found);

            static std::wstring GetPathFromCommand(const std::wstring &uninstallCommand);
            static std::wstring SearchAppUserModel(const std::wstring &displayName);
            static std::wstring GetAssociationPath(const std::wstring &extName);
            static std::wstring GetInstallPath(const std::wstring &displayName);

        public:
            // Unsafe
            static void UpdatePortableLauncher(LauncherConfig &out);
            static bool FindLaunchers(std::list<LauncherConfig> &found);

            static std::string GetConfigFileA(bool readOnly = true);
            static void Load();
            // Reads persisted launcher metadata without loading runtime presets or callbacks.
            static void LoadLauncherInfo();
            static bool LoadLauncherSettings();
            static bool LoadLauncherSettings(const nlohmann::json &config, const std::wstring &path, LauncherConfig &out,
                std::optional<LauncherType> type = std::nullopt);
            static bool LoadLauncherSettings(const std::wstring &path, LauncherConfig &out,
                std::optional<LauncherType> type = std::nullopt);
            static json GetConfig();
            static bool IsBackgroundEnabled();
            static void LoadExitFSEOnHomeExit();
            static void Save();

            static void SaveWindowPlacement(int cmdShow, const RECT & rcNormalPosition);
            static int LoadWindowPlacement(RECT * prcNormalPosition);

            static void SaveUpdateVersion(const std::wstring &lastVersion);

            static std::wstring GetApplicationName(const std::wstring &filePath);

            static std::wstring GetFileDescription(const std::wstring &filePath);

            static bool IsConfigured();


            static LauncherType GetConfiguredLauncher(const std::wstring& startCommand, const std::wstring& startArg);
            // path is the installation directory for file presets, the full command for Custom, or the app ID for Native.
            // An empty directory keeps the preset command; protocol commands are never prefixed.
            static bool GetLauncherDefaults(LauncherType type, const std::wstring& path, LauncherConfig& out);
            static LauncherConfig GetLauncherDefaults(LauncherType type, const std::wstring& path);

            static LauncherConfig Launcher;

            static bool bBaseLoaded;
            static bool bLauncherLoaded;

            static bool    CustomSettings;

            static LogLevels LogLevel;
            static std::wstring LogPath;

            static bool AggressiveMode;
            static bool FseOnStartup;
            static bool QuickStart;
            static bool AsAdmin;

            static bool SplashShowAnimation;
            static bool SplashShowLogo;
            static bool SplashLargeLogo;
            static bool SplashShowText;
            static std::wstring SplashCustomText;

            static bool SplashShowVideo;
            static bool SplashTillEnd;
            static std::wstring SplashVideoPath;
            static bool SplashVideoMute;
            static bool SplashVideoLoop;
            static bool SplashVideoPause;
            static bool SplashSimplifiedSwitch;
            static bool SplashSimplifiedSwitchText;

            static bool CleanupFailedStart;
            static DWORD RestartDelay;

            static std::list<StartupApp> StartupApps;

            static bool ExitFSEOnHomeExit;

            static bool HotkeysEnable;

            static bool         UpdatePreRelease;
            static bool         UpdateNotifications;
            static int          UpdateCheckInterval;
            static std::wstring UpdateLastCheck;
            static std::wstring UpdateLastVersion;
            static std::wstring Locale;

            enum AllyMouseMode
            {
                MouseDisabled = 0,
                CopyDesktopSticks = 1,
                WindowsGamepadCursorMode = 2
            };

            static bool         AllyHidEnable;
            static int          AllyHidModeMouse;
            static bool         AllyControlModeHotkeys;
            static bool         AllyControlModeHaptic;
            static bool         AllyHidExtraCommandsEnable;
            static std::wstring AllyHidACPress;
            static std::wstring AllyHidACHold;
            static std::wstring AllyHidCCPress;
            static std::wstring AllyHidLibraryPress;
            static std::wstring AllyHidModeACPress;
            static std::wstring AllyHidModeACHold;
            static std::wstring AllyHidModeCCPress;
            static std::wstring AllyHidModeLibraryPress;
    };
}

using namespace AnyFSE::Configuration;
