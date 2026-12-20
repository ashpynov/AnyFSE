#include "Task.hpp"
#include "Configuration/Config.hpp"
#include "Configuration/EscalationProtection.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Process.hpp"
#include "App/Constants.hpp"
#include "App/Launchers.hpp"
#include "Tools/Registry.hpp"
#include "Ally/Ally.hpp"
#include "Ally/ACSEfilter/Config.h"
#include "Tools/Elevated.hpp"

namespace AnyFSE::App::Task
{
    namespace c = App::Constants;

    namespace
    {
        HRESULT HRESULT_FROM_LAST_ERROR(bool result)
        {
            return result ? S_OK : HRESULT_FROM_WIN32(GetLastError());
        }
    }

    HRESULT RegisterDialog()
    {
        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::RegisterArgument));
    }

    HRESULT HasRegistration()
    {
        return Packages::IsPackageInstalled(Paths::PackageFamilyName()) ? S_OK : S_FALSE;
    }

    HRESULT RegisterSilent()
    {
        if (!Packages::RemovePackage(Paths::PackageFamilyName(), true)) return E_FAIL;
        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::RegisterSilentArguments, true));
    }

    HRESULT StartBackground()
    {
        if (Registry::KeyExists(c::UninstallAnyFseRegKey)
            && !Registry::ValueExists(c::AnyFseUsersRegKey, Paths::UserId()))
        {
            Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::RegisterSilentArguments, true);
        }

        if (!Config::IsConfigured())
        {
            Elevated::SetInjectorEnabled(false);
            Ally::SetACSEFilterOptions(0);
            return S_OK;
        }

        Config::Load();
        Config::LoadLauncherSettings();
        Elevated::SetInjectorEnabled(Config::AllyHidEnable);
        Ally::SetACSEFilterOptions(Config::AllyHidEnable ? ACSEFilter::Config::AllSuppressionOptions : 0);

        if (FindWindow(c::BackgroundWindowClass, nullptr) || !Config::IsBackgroundEnabled())
            return S_OK;

        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::BackgroundArgument));
    }

    HRESULT CleanupShared()
    {
        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / L"unins000.exe", L"/s /removeall"));
    }

    HRESULT StartLauncher()
    {
        Config::Load();
        Config::LoadLauncherSettings();
        return HRESULT_FROM_WIN32(EscalationProtection::Start(Config::Launcher.StartCommand, Config::Launcher.StartArg, true));
    }

    HRESULT StartStartupApps()
    {
        Config::Load();
        App::Launchers::LaunchStartupApps(true);
        return S_OK;
    }

    HRESULT EnableDevMode()
    {
        Config::Load();
        return HRESULT_FROM_LAST_ERROR(Registry::WriteDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue, 1));
    }

    HRESULT DisableDevMode()
    {
        Config::Load();
        return HRESULT_FROM_LAST_ERROR(Registry::WriteDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue, 0));
    }

}
