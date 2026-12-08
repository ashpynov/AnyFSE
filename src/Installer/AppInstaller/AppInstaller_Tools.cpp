#include <string>
#include <windows.h>
#include <filesystem>

#include "AppInstaller.hpp"
#include "Installer/Constants.hpp"
#include "App/Constants.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Process.hpp"
#include "Ally/Services.hpp"
#include "Tools/Elevated.hpp"


namespace AnyFSE::Installer
{
    namespace c = App::Constants;

    namespace
    {
        constexpr char MinimumUpdateUninstallVersion[] = "0.99.0";
        constexpr wchar_t DisplayVersionValue[] = L"DisplayVersion";
    }

    std::wstring GetInstalledVersion()
    {
        const std::filesystem::path executable = Paths::InstallPath() / c::AnyFseExe;
        if (!std::filesystem::is_regular_file(executable)) return {};
        std::wstring version = Process::GetFileVersion(executable);
        if (!version.empty()) return version;
        version = Registry::ReadString(c::UninstallAnyFseRegKey, DisplayVersionValue);
        if (!version.empty()) return version;
        return Registry::ReadString(Constants::UninstallUserAnyFseRegKey, DisplayVersionValue);
    }

    bool HasMatchingInstallation(bool installed, std::wstring_view installedVersion, std::wstring_view installerVersion)
    {
        return installed && !installedVersion.empty() && installedVersion == installerVersion;
    }

    InstallMode SelectInstallMode(bool hasRegistration, bool installed, bool autoUpdate, std::wstring_view installedVersion)
    {
        const std::wstring installerVersion = TEXT(VER_DISPLAY_VERSION_STR);
        if (!hasRegistration && HasMatchingInstallation(installed, installedVersion, installerVersion))
            return InstallMode::RegisterOnly;
        return autoUpdate || hasRegistration || installed ? InstallMode::Update : InstallMode::Install;
    }

    namespace
    {
        bool WaitForServiceState(SC_HANDLE service, DWORD desiredState, DWORD timeoutMs)
        {
            const ULONGLONG deadline = GetTickCount64() + timeoutMs;

            for (;;)
            {
                SERVICE_STATUS_PROCESS status = {};
                DWORD bytesNeeded = 0;
                if (!QueryServiceStatusEx(
                        service,
                        SC_STATUS_PROCESS_INFO,
                        reinterpret_cast<LPBYTE>(&status),
                        sizeof(status),
                        &bytesNeeded))
                {
                    return false;
                }

                if (status.dwCurrentState == desiredState)
                {
                    return true;
                }

                if (GetTickCount64() >= deadline)
                {
                    return false;
                }

                Sleep(250);
            }
        }
    }

    bool AppInstaller::CopyFiles( const std::wstring & sourcePath, const std::wstring & destPath)
    {
        namespace fs = std::filesystem;

        fs::create_directories(destPath);
        fs::copy(sourcePath, destPath, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        return true;
    }

    bool AppInstaller::IsInjectorServiceInstalled()
    {
        DWORD state = 0;
        return Ally::Services::QueryState(c::InjectorServiceName, state);
    }

    bool AppInstaller::EnableInjectorService()
    {
        return Elevated::SetInjectorEnabled(true);
    }

    bool AppInstaller::IsNeedEnableAsusOptimization()
    {
        return Process::FindFirstByExe(App::Constants::ArmouryCrateServiceProcess) && !Process::FindFirstByExe(App::Constants::AsusOptimizationProcess);
    }
    bool AppInstaller::EnableAsusOptimization()
    {
        return Ally::Services::EnableAsusOptimizationService();
    }

};
