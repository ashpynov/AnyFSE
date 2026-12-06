#pragma once

namespace AnyFSE::App::Constants
{
    // Package / identity
    inline constexpr wchar_t PackageFamilyName[] = L"ArtemShpynov.AnyFSE_by4wjhxmygwn4";
    inline constexpr char FolderRegistrationVersion[] = "0.90.26";
    inline constexpr wchar_t AppUserModelId[] = L"ArtemShpynov.AnyFSE_by4wjhxmygwn4!App";
    inline constexpr wchar_t HomeAppPackageNamePrefix[] = L"ArtemShpynov.AnyFSE.";
    inline constexpr wchar_t PackagePublisherId[] = L"by4wjhxmygwn4";
    inline constexpr wchar_t PackageApplicationId[] = L"App";
    inline constexpr wchar_t PackageAtomName[] = L"ArtemShpynov.AnyFSE_by4wjhxmygwn4";
    inline constexpr wchar_t WaitingExitMutex[] = L"ArtemShpynov.AnyFSE_WaitingExitFSE";

    // Winlogon shell readiness events (opened only when Windows has created them).
    inline constexpr wchar_t ShellDesktopSwitchEvent[] = L"ShellDesktopSwitchEvent";

    // Product files
    inline constexpr wchar_t AnyFseSettingsDll[] = L"AnyFSE.Settings.dll";
    inline constexpr wchar_t AnyFseExe[] = L"AnyFSE.exe";
    inline constexpr wchar_t StartMenuShortcutFile[] = L"AnyFSE.lnk";
    inline constexpr wchar_t EnterFseArgument[] = L"/FSE";
    inline constexpr wchar_t SettingsArgument[] = L"/Settings";
    inline constexpr wchar_t AnyFseConfigFile[] = L"AnyFSE.json";
    inline constexpr wchar_t AppLocalStateDirectory[] = L"LocalState";
    inline constexpr wchar_t AppLocalCacheDirectory[] = L"LocalCache";
    inline constexpr const wchar_t* PopupperProcessNames[] = { L"SystemSettings.exe", L"RtkUWP.exe", L"Nahimic3.exe" };
    inline constexpr wchar_t AnyFseTaskName[] = L"AnyFSE";
    inline constexpr wchar_t ElevatedEventPrefix[] = L"Local\\AnyFSE.Task.Command.";
    inline constexpr wchar_t ElevatedCallMutex[] = L"Local\\AnyFSE.Task.CallMutex";
    inline constexpr wchar_t ElevatedStartLauncher[] = L"StartLauncher";
    inline constexpr wchar_t ElevatedStartupApps[] = L"StartupApps";
    inline constexpr wchar_t ElevatedEnableGamingHandheld[] = L"EnableGamingHandheld";
    inline constexpr wchar_t ElevatedRestoreGamingPC[] = L"RestoreGamingPC";
    inline constexpr wchar_t ElevatedHidListener[] = L"ElevatedHidListener";
    inline constexpr wchar_t ElevatedRegisterHomeApp[] = L"RegisterHomeApp";

    inline constexpr wchar_t AnyFseTaskArgument[] = L"/task";
    inline constexpr char AnyFseTaskArgumentA[] = "/task";
    inline constexpr wchar_t TaskSchedulerRoot[] = L"\\";
    inline constexpr wchar_t AnyFseTaskGroupSid[] = L"S-1-5-32-544";
    inline constexpr wchar_t AnyFseTaskSecurityDescriptor[] = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGX;;;BU)";
    inline constexpr wchar_t InstallerExePrefix[] = L"AnyFSE.Installer.";
    inline constexpr wchar_t InstallerExeSuffix[] = L".exe";
    inline constexpr wchar_t UninstallerExe[] = L"unins000.exe";
    inline constexpr wchar_t UninstallerUpdateArguments[] = L"/s /u /v1";
    inline constexpr wchar_t InjectorExe[] = L"AnyFSE.ACSEFilterInjector.exe";

    // ASUS / ACSE integration
    inline constexpr wchar_t InjectorServiceName[] = L"ACSEFilterInjector";
    inline constexpr wchar_t InjectorServiceArgument[] = L"--service";
    inline constexpr wchar_t CreateServiceArgument[] = L"--create-service";
    inline constexpr wchar_t RemoveServiceArgument[] = L"--remove-service";
    inline constexpr wchar_t InjectorServiceDisplayName[] = L"AnyFSE ACSE Filter Injector";
    inline constexpr wchar_t InjectorServiceDescription[] = L"Injects ACSEFilterHook into ASUS Optimization process and blocks it from ASUS-specific keys processing.";


    inline constexpr wchar_t AsusOptimizationService[] = L"ASUSOptimization";
    inline constexpr wchar_t AsusOptimizationProcess[] = L"AsusOptimization.exe";
    inline constexpr wchar_t ArmouryCrateServiceProcess[] = L"ArmouryCrateSE.Service.exe";

    // Windows imports used by ACSEFilter.
    inline constexpr char DeviceIoControlFunction[] = "DeviceIoControl";

    // Registry
    inline constexpr wchar_t GameBarRegKey[] = L"HKEY_CURRENT_USER\\Software\\Microsoft\\GameBar";
    inline constexpr wchar_t LegacyGamepadXboxGuideButtonEnabledRegValue[] = L"LegacyGamepadXboxGuideButtonEnabled";
    inline constexpr wchar_t UninstallAnyFseRegKey[] = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\AnyFSE";
    inline constexpr wchar_t DeviceFormRegKey[] = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\OEM";
    inline constexpr wchar_t DeviceFormRegValue[] = L"DeviceForm";
    inline constexpr wchar_t DeviceFormBackupRegValue[] = L"DeviceForm_AnyFSE";
    inline constexpr unsigned long HandheldDeviceForm = 46;
    inline constexpr wchar_t GamingHomeAppRegKey[] = L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\GamingConfiguration";
    inline constexpr wchar_t GamingHomeAppRegValue[] = L"GamingHomeApp";
    inline constexpr wchar_t StartupToGamingHomeRegValue[] = L"StartupToGamingHome";
    inline constexpr wchar_t StartupToGamingHomeRestoreRegValue[] = L"StartupToGamingHome_Restore";
    inline constexpr wchar_t SystemDialogResultsRegKey[] = L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\GamingConfiguration\\SystemDialogResults";
    inline constexpr wchar_t EnterGamingPostureConfirmationRegValue[] = L"EnterGamingPostureConfirmation";
    inline constexpr wchar_t EnterGamingPostureConfirmationConfigRegValue[] = L"EnterGamingPostureConfirmation_Config";
    inline constexpr wchar_t EnterGamingPostureConfirmationRestoreRegValue[] = L"EnterGamingPostureConfirmation_Restore";

    // ASUS MCU synchronization and the current user's AC SE profiles.
    inline constexpr wchar_t AllyMcuMutex[] = L"AsusMCUHIDMutex";
    inline constexpr wchar_t AllyAacNbHalMutex[] = L"Global\\AacNBHalMutex";
    inline constexpr wchar_t AllyGamepadDeviceMutex[] = L"ACSE_GamepadCustomize__AFX__DevMtx";
    inline constexpr wchar_t AllyGamepadConfigRegKey[] = L"HKCU\\Software\\ASUS\\ARMOURY CRATE Service\\GamepadCustomize";
    inline constexpr wchar_t AllyProfileModeRegValue[] = L"GameBuzzMode";
    inline constexpr wchar_t AllyPreviousProfileModeRegValue[] = L"PrevGameBuzzMode";
    inline constexpr wchar_t GameInputRegKey[] = L"HKCU\\Volatile Environment\\GameInput";
    inline constexpr wchar_t GameInputMouseModeActiveRegValue[] = L"MouseModeActive";
    inline constexpr wchar_t AllyProfileRootPath[] =
        L"%LOCALAPPDATA%\\Packages\\B9ECED6F.ArmouryCrateSE_qmba6cd70vzyy\\LocalState\\GamepadCustomize";
    inline constexpr wchar_t AllyDesktopProfilePath[] = L"Profiles\\_sys_desktop.json";
    inline constexpr wchar_t AllyGamepadProfilePath[] = L"Profiles\\_sys_gamepad.json";
    inline constexpr wchar_t AllyTemplates[] = L"Templates";
    inline constexpr wchar_t AllySystemTemplates[] = L"SystemTemplates";
    inline constexpr wchar_t AllyDesktopTemplateId[] = L"_sys_desktop";
    inline constexpr wchar_t AllyGamepadTemplateId[] = L"_sys_gamepad";
    inline constexpr wchar_t AllyCombKeys[] = L"CombKeys";

    inline constexpr wchar_t GamepadCursorIconPath[] = L"@/Assets/gamepad_cursor";

    // Installer / updater assets
    inline constexpr wchar_t InstallerSilentArgument[] = L"/s";
    inline constexpr wchar_t InstallerAutoUpdateArgument[] = L"/autoupdate";
    inline constexpr char InstallerLogName[] = "AnyFSE.Installer";
    inline constexpr wchar_t AppxManifestFile[] = L"AppxManifest.xml";
    inline constexpr wchar_t CustomCapabilityFile[] = L"CustomCapability.SCCD";
    inline constexpr wchar_t ResourceIndexFile[] = L"resources.pri";
    inline constexpr wchar_t AssetsDirectory[] = L"Assets";
    inline constexpr wchar_t FullscreenIconFile[] = L"fullscreen-icon.ico";
    inline constexpr wchar_t FullscreenLightIconFile[] = L"fullscreen-icon.theme-light.ico";
    inline constexpr wchar_t SettingsIconFile[] = L"settings-icon.ico";
    inline constexpr wchar_t SettingsLightIconFile[] = L"settings-icon.theme-light.ico";
    inline constexpr wchar_t PersonalizeRegKey[] = L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    inline constexpr wchar_t SystemUsesLightThemeRegValue[] = L"SystemUsesLightTheme";

    // Launcher HomeApp package and generated resources.
    inline constexpr wchar_t HomeAppDirectory[] = L"HomeApp";
    inline constexpr wchar_t UserDataRootPath[] = L"%LOCALAPPDATA%\\AnyFSE";
    inline constexpr wchar_t DataRootPath[] = L"%PROGRAMDATA%\\AnyFSE";
    inline constexpr wchar_t InstallRootPath[] = L"%PROGRAMFILES%\\AnyFSE";
    inline constexpr wchar_t TempRootPath[] = L"%LOCALAPPDATA%\\Temp\\AnyFSE";
    inline constexpr wchar_t HomeAppManifestTemplateFile[] = L"AppxManifest.template";

    inline constexpr wchar_t AppModelUnlockRegKey[] = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\AppModelUnlock";
    inline constexpr wchar_t AllowDevelopmentRegValue[] = L"AllowDevelopmentWithoutDevLicense";
    inline constexpr wchar_t ZipExtension[] = L".zip";
    inline constexpr wchar_t ReleaseZipPrefix[] = L"AnyFSE.";
    inline constexpr wchar_t TempInstallDirName[] = L"AnyFSE_install";
    inline constexpr wchar_t GitHubReleaseRoot[] = L"https://github.com/ashpynov/AnyFSE/releases/download/v";
    inline constexpr wchar_t CodebergReleaseRoot[] = L"https://codeberg.org/ashpynov/AnyFSE/releases/download/v";
    inline constexpr wchar_t UpdaterCommandMessage[] = L"AnyFSE.Updater.Command";
    inline constexpr wchar_t AnyFseProtocolSettings[] = L"anyfse://settings";
    inline constexpr wchar_t AnyFseProtocolRegKey[] = L"HKEY_LOCAL_MACHINE\\Software\\Classes\\anyfse";
    inline constexpr wchar_t AnyFseProtocolIconRegKey[] = L"HKEY_LOCAL_MACHINE\\Software\\Classes\\anyfse\\DefaultIcon";
    inline constexpr wchar_t AnyFseProtocolCommandRegKey[] = L"HKEY_LOCAL_MACHINE\\Software\\Classes\\anyfse\\shell\\open\\command";
    inline constexpr wchar_t AnyFseProtocolDescription[] = L"URL:AnyFSE Protocol";
    inline constexpr wchar_t UrlProtocolRegValue[] = L"URL Protocol";
    inline constexpr wchar_t ProtocolSeparator[] = L"://";
    inline constexpr wchar_t AnyFseProtocolHidListener[] = L"anyfse://HidListener";
    inline constexpr wchar_t HidListenerArgument[] = L"/HidListener";
    inline constexpr wchar_t HidListenerAutorunKey[] = L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    inline constexpr wchar_t HidListenerAutorunValue[] = L"AnyFSE Hotkeys";
    inline constexpr wchar_t MainWindowClass[] = L"AnyFSE";
    inline constexpr wchar_t VideoWindowClass[] = L"AnyFSE.VideoWindow";
    inline constexpr wchar_t SettingsDialogClass[] = L"AnyFSESettingsDialogClass";
    inline constexpr wchar_t SettingsLineClass[] = L"AnyFSE_SettingsLineClass";
    inline constexpr wchar_t TooltipWindowClass[] = L"STATIC";
    inline constexpr wchar_t UpdaterNotifyWindowClass[] = L"AnyFSE_Updater_NotifyWnd";
    inline constexpr wchar_t UpdaterUserAgentHeader[] = L"User-Agent: AnyFSE-Updater\r\n";
    inline constexpr wchar_t UpdaterGitHubAcceptHeader[] = L"Accept: application/vnd.github.v3+json\r\n";
    inline constexpr wchar_t UpdaterSessionUserAgent[] = L"AnyFSE-Updater/1.0";
    inline constexpr wchar_t UpdaterTempExePrefix[] = L"AnyFSE.";
    inline constexpr wchar_t UpdaterTempExeSuffix[] = L".Update.exe";

}

namespace Constants = AnyFSE::App::Constants;
