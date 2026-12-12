#include "AppTask.hpp"
#include "Constants.hpp"
#include "Configuration/Config.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Process.hpp"
#include "App/Constants.hpp"
#include "Tools/Registry.hpp"

namespace AnyFSE::AppTask
{
    namespace c = App::Constants;

    static HRESULT HRESULT_FROM_LAST_ERROR(bool result)
    {
        return result ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    }

    HRESULT RegisterDialog()
    {
        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, L""));
    }

    HRESULT HasRegistration()
    {
        return Config::IsConfigured() ? S_OK : S_FALSE;
    }

    HRESULT RegisterSilent()
    {
        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::RegisterSilentArguments, true));
    }

    HRESULT StartBackground()
    {
        if (   !Config::IsConfigured()
            || FindWindow(c::BackgroundWindowClass, nullptr)
            || !Config::IsBackgroundEnabled() )
            return S_OK;

        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::BackgroundArgument));
    }

    HRESULT StartLauncher()
    {
        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::LauncherArgument));
    }

    HRESULT StartStartupApps()
    {
        return HRESULT_FROM_WIN32(Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::AdminAppsArgument));
    }

    HRESULT EnableDevMode()
    {
        return HRESULT_FROM_LAST_ERROR(Registry::WriteDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue, 1));
    }

    HRESULT DisableDevMode()
    {
        return HRESULT_FROM_LAST_ERROR(Registry::WriteDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue, 0));
    }

}
