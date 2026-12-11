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

    HRESULT EnableGamingHandheld()
    {
        const DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, 0);
        if (deviceForm != c::HandheldDeviceForm)
        {
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, deviceForm);
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, c::HandheldDeviceForm);
        }
        return S_OK;
    }

    HRESULT RestoreGamingPC()
    {
        if (Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue) != c::HandheldDeviceForm
            || !Registry::ValueExists(c::DeviceFormRegKey, c::DeviceFormBackupRegValue))
            return S_FALSE;

        const DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, 0);
        if (deviceForm == 0)
            Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormRegValue);
        else
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, deviceForm);

        Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormBackupRegValue);
        return S_OK;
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
