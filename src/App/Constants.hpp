#pragma once

namespace AnyFSE::App::Constants
{
    // Package / identity
    inline constexpr wchar_t LegacyPackageFamilyName[] = L"ArtemShpynov.AnyFSE_by4wjhxmygwn4";
    inline constexpr wchar_t LegacyAppUserModelId[] = L"ArtemShpynov.AnyFSE_by4wjhxmygwn4!App";
    inline constexpr wchar_t PackageNamePrefix[] = L"ArtemShpynov.AnyFSE.";
    inline constexpr wchar_t HomeAppPackageNamePrefix[] = L"ArtemShpynov.AnyFSE.HomeApp.";
    inline constexpr wchar_t PackagePublisherId[] = L"by4wjhxmygwn4";
    inline constexpr wchar_t PackageApplicationId[] = L"App";
    inline constexpr wchar_t PackageAtomName[] = L"ArtemShpynov.AnyFSE_by4wjhxmygwn4";
    inline constexpr wchar_t WaitingExitMutex[] = L"ArtemShpynov.AnyFSE_WaitingExitFSE";

    // Winlogon shell readiness events (opened only when Windows has created them).
    inline constexpr wchar_t ShellDesktopSwitchEvent[] = L"ShellDesktopSwitchEvent";

    // Product files
    inline constexpr wchar_t AnyFseSettingsDll[] = L"AnyFSE.Settings.dll";
    inline constexpr wchar_t AnyFseExe[] = L"AnyFSE.exe";
    inline constexpr wchar_t TaskDll[] = L"AnyFSE.Task.dll";
    inline constexpr wchar_t LegacyTaskExe[] = L"AnyFSE.Task.exe";
    inline constexpr wchar_t LegacyElevatedExe[] = L"AnyFSE.Elevated.exe";
    inline constexpr wchar_t LauncherArgument[] = L"/launcher";
    inline constexpr char LauncherArgumentA[] = "/launcher";
    inline constexpr wchar_t AdminAppsArgument[] = L"/adminapps";
    inline constexpr char AdminAppsArgumentA[] = "/adminapps";
    inline constexpr wchar_t AnyFseConfigFile[] = L"AnyFSE.json";
    inline constexpr wchar_t AppLocalStateDirectory[] = L"LocalState";
    inline constexpr wchar_t AppLocalCacheDirectory[] = L"LocalCache";
    inline constexpr wchar_t AppTempStateDirectory[] = L"TempState";
    inline constexpr const wchar_t* PopupperProcessNames[] = { L"SystemSettings.exe", L"RtkUWP.exe", L"Nahimic3.exe" };
    inline constexpr wchar_t AnyFseTaskName[] = L"AnyFSE Task";
    inline constexpr wchar_t ElevatedStartLauncher[] = L"StartLauncher";
    inline constexpr wchar_t ElevatedStartupApps[] = L"StartupApps";
    inline constexpr wchar_t ElevatedEnableGamingHandheld[] = L"EnableGamingHandheld";
    inline constexpr wchar_t ElevatedRestoreGamingPC[] = L"RestoreGamingPC";
    inline constexpr wchar_t ElevatedBackground[] = L"Background";
    inline constexpr wchar_t ElevatedRegisterDialog[] = L"RegisterDialog";
    inline constexpr wchar_t ElevatedRegisterSilent[] = L"RegisterSilent";
    inline constexpr wchar_t ElevatedHasRegistration[] = L"HasRegistration";
    inline constexpr wchar_t RegisterArgument[] = L"/register";
    inline constexpr char RegisterArgumentA[] = "/register";
    inline constexpr char SilentArgumentA[] = "/silent";
    inline constexpr wchar_t RegisterSilentArguments[] = L"/register /silent";
    inline constexpr char RegisterSilentArgumentsA[] = "/register /silent";

    inline constexpr wchar_t AnyFseTaskArgument[] = L"/task-$(Arg0) /event-$(Arg1)";
    inline constexpr char AnyFseTaskArgumentA[] = "/task-";
    inline constexpr wchar_t EventPrefix[] = L"Global\\AnyFSE.Task.";
    inline constexpr wchar_t SystemHelperTaskName[] = L"AnyFSE System Helper";
    inline constexpr wchar_t SystemDevModeEnable[] = L"devmode-enable";
    inline constexpr wchar_t SystemDevModeDisable[] = L"devmode-disable";
    inline constexpr wchar_t TaskSchedulerRoot[] = L"\\";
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
    inline constexpr wchar_t UninstallDisplayVersionRegValue[] = L"DisplayVersion";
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

    // Launcher HomeApp package and generated resources.
    inline constexpr wchar_t HomeAppDirectory[] = L"HomeApp";
    inline constexpr wchar_t BaseAppDirectory[] = L"AnyFSEApp";
    inline constexpr wchar_t DataRootPath[] = L"%PROGRAMDATA%\\AnyFSE";
    inline constexpr wchar_t InstallRootPath[] = L"%PROGRAMFILES%\\AnyFSE";
    inline constexpr wchar_t PackagesRootPath[] = L"%LOCALAPPDATA%\\Packages";
    inline constexpr wchar_t UserTempPath[] = L"%TEMP%";
    inline constexpr wchar_t PlayniteConfigPath[] = L"%APPDATA%\\Playnite";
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
    inline constexpr wchar_t ProtocolSeparator[] = L"://";
    inline constexpr wchar_t BackgroundArgument[] = L"/Background";
    inline constexpr wchar_t BackgroundWindowClass[] = L"AnyFSE Background";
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
